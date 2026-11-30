#!/usr/bin/env python3
"""Unified multi-agent environment doctor and CI-aligned check runner for Kanade.

Discovers local build/test/lint tools across PATH, project .venv, PlatformIO,
Emscripten emsdk, and WinLibs MinGW (skipping Windows Store python stubs), falls
back to direct g++/clang++ Unity compilation when PlatformIO is unavailable, and
reports explicit PASS / SKIP / FAIL status for every CI gate.

    python tools/check.py --doctor
    python tools/check.py --bootstrap
    python tools/check.py
    python tools/check.py --all
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
IS_WINDOWS = os.name == "nt"
EXE = ".exe" if IS_WINDOWS else ""

CHORD_MAP_OUTPUTS = (
    ROOT / "data" / "chord_map.machine.csv",
    ROOT / "data" / "chord_map.machine.report.txt",
    ROOT / "include" / "chord_map.inc",
    ROOT / "include" / "chord_keys.inc",
    ROOT / "web" / "chord_keys.js",
    ROOT / "web" / "hotspot-mock.html",
    ROOT / "src" / "config_page.inc",
)

WASM_SENSITIVE_PATHS = {
    "include/chord_core.h",
    "include/chord_timing.h",
    "include/settings.h",
    "src/chord_engine.cpp",
    "src/chord_match.cpp",
    "src/chord_timing.cpp",
    "wasm/chord_api.cpp",
    "wasm/emsdk-version.txt",
    "tools/build_chord_wasm.py",
}


@dataclass(frozen=True)
class ToolInfo:
    name: str
    path: Path | None
    version: str
    note: str = ""


@dataclass(frozen=True)
class CheckResult:
    name: str
    status: str  # "PASS", "SKIP", "FAIL"
    detail: str


def _venv_bin_dir() -> Path:
    return ROOT / ".venv" / ("Scripts" if IS_WINDOWS else "bin")


def _is_windowsapps_stub(path: Path) -> bool:
    return IS_WINDOWS and "microsoft\\windowsapps" in str(path).lower()


def _safe_exists(path: Path) -> tuple[bool, bool]:
    """Return (exists, permission_denied) using os.stat so WinError 5 is surfaced."""
    try:
        st = os.stat(path)
        return stat.S_ISREG(st.st_mode), False
    except PermissionError:
        return False, True
    except OSError:
        return False, False


def _probe_version(cmd: Sequence[str], env: dict[str, str]) -> str | None:
    try:
        proc = subprocess.run(
            list(cmd),
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=15,
            env=env,
            check=False,
        )
    except (OSError, subprocess.SubprocessError):
        return None
    if proc.returncode != 0:
        return None
    combined = (proc.stdout or proc.stderr).strip()
    first = combined.splitlines()[0].strip() if combined else "ok"
    return first


def _path_candidates(names: Sequence[str]) -> list[Path]:
    found: list[Path] = []
    raw_path = os.environ.get("PATH", "")
    for entry in raw_path.split(os.pathsep):
        clean = entry.strip().strip('"')
        if not clean:
            continue
        base = Path(clean)
        for name in names:
            found.append(base / name)
    return found


def _glob_home(rel_dir: str, pattern: str) -> tuple[list[Path], bool]:
    try:
        home = Path.home()
        target = home / rel_dir
        os.stat(target)
        return sorted(target.glob(pattern), reverse=True), False
    except PermissionError:
        return [], True
    except OSError:
        return [], False


def _resolve_tool(
    label: str,
    candidates: Sequence[Path],
    version_args: Sequence[str],
    env: dict[str, str],
    extra_denied: bool = False,
) -> ToolInfo:
    denied = extra_denied
    seen: set[str] = set()
    for candidate in candidates:
        key = os.path.normcase(str(candidate))
        if key in seen:
            continue
        seen.add(key)
        if _is_windowsapps_stub(candidate):
            continue
        exists, perm_err = _safe_exists(candidate)
        if perm_err:
            denied = True
            continue
        if not exists:
            continue
        ver = _probe_version([str(candidate), *version_args], env)
        if ver is not None:
            return ToolInfo(label, candidate, ver)
    note = (
        "家目錄或外部路徑受沙盒阻擋（Access denied）；可申請非沙盒權限或改用內建後援"
        if denied
        else "未安裝或不在搜尋路徑內"
    )
    return ToolInfo(label, None, "-", note)


def discover_tools() -> tuple[dict[str, ToolInfo], dict[str, str]]:
    base_env = os.environ.copy()
    venv_dir = _venv_bin_dir()

    home: Path | None = None
    home_denied = False
    try:
        home = Path.home()
    except PermissionError:
        home_denied = True

    local_app = (
        Path(os.environ["LOCALAPPDATA"]) if "LOCALAPPDATA" in os.environ else None
    )

    py_names = ["python.exe", "python3.exe"] if IS_WINDOWS else ["python3", "python"]
    py_candidates: list[Path] = [
        venv_dir / f"python{EXE}",
        Path(sys.executable),
    ]
    if local_app is not None:
        py_candidates.append(local_app / "Python" / "bin" / "python.exe")
    py_candidates.extend(_path_candidates(py_names))

    pio_names = ["pio.exe", "platformio.exe"] if IS_WINDOWS else ["pio", "platformio"]
    pio_candidates: list[Path] = [venv_dir / f"pio{EXE}"]
    pio_candidates.extend(_path_candidates(pio_names))
    if home is not None:
        pio_sub = "Scripts" if IS_WINDOWS else "bin"
        pio_candidates.append(home / ".platformio" / "penv" / pio_sub / f"pio{EXE}")

    cxx_names = ["g++.exe", "clang++.exe"] if IS_WINDOWS else ["g++", "clang++", "c++"]
    cxx_candidates: list[Path] = _path_candidates(cxx_names)
    if local_app is not None and IS_WINDOWS:
        cxx_candidates.append(local_app / "WinLibs" / "mingw64" / "bin" / "g++.exe")
        winget_pkgs = local_app / "Microsoft" / "WinGet" / "Packages"
        try:
            if winget_pkgs.is_dir():
                for pkg in sorted(winget_pkgs.glob("BrechtSanders.WinLibs*")):
                    cxx_candidates.append(pkg / "mingw64" / "bin" / "g++.exe")
        except OSError:
            pass

    cf_names = ["clang-format.exe"] if IS_WINDOWS else ["clang-format"]
    cf_candidates: list[Path] = [venv_dir / f"clang-format{EXE}"]
    cf_candidates.extend(_path_candidates(cf_names))
    if IS_WINDOWS:
        cf_candidates.append(Path("C:/Program Files/LLVM/bin/clang-format.exe"))

    ruff_candidates: list[Path] = [
        venv_dir / f"ruff{EXE}",
        *_path_candidates([f"ruff{EXE}"]),
    ]
    mypy_candidates: list[Path] = [
        venv_dir / f"mypy{EXE}",
        *_path_candidates([f"mypy{EXE}"]),
    ]

    emcc_names = ["emcc.bat", "emcc.exe", "emcc"] if IS_WINDOWS else ["emcc"]
    emcc_candidates: list[Path] = _path_candidates(emcc_names)
    if home is not None:
        emcc_leaf = "emcc.bat" if IS_WINDOWS else "emcc"
        emcc_candidates.append(home / "emsdk" / "upstream" / "emscripten" / emcc_leaf)

    node_names = ["node.exe"] if IS_WINDOWS else ["node"]
    node_candidates: list[Path] = _path_candidates(node_names)
    emsdk_nodes, node_denied = _glob_home("emsdk/node", f"*/bin/node{EXE}")
    node_candidates.extend(emsdk_nodes)
    if IS_WINDOWS:
        node_candidates.append(Path("C:/Program Files/nodejs/node.exe"))

    mozc_candidates: list[Path] = [
        *_path_candidates(["mozc_emacs_helper"]),
        Path("/usr/bin/mozc_emacs_helper"),
    ]

    python_info = _resolve_tool("python", py_candidates, ["--version"], base_env)

    # Build enriched child environment before probing tools that invoke python/node.
    prepend_dirs: list[str] = []
    if venv_dir.is_dir():
        prepend_dirs.append(str(venv_dir))
    if python_info.path is not None:
        prepend_dirs.append(str(python_info.path.parent))

    prelim_env = base_env.copy()
    if prepend_dirs:
        prelim_env["PATH"] = os.pathsep.join([*prepend_dirs, base_env.get("PATH", "")])

    node_info = _resolve_tool(
        "node", node_candidates, ["--version"], prelim_env, home_denied or node_denied
    )
    if node_info.path is not None:
        prepend_dirs.append(str(node_info.path.parent))
        prelim_env["PATH"] = os.pathsep.join([*prepend_dirs, base_env.get("PATH", "")])

    pio_info = _resolve_tool(
        "pio", pio_candidates, ["--version"], prelim_env, home_denied
    )
    cxx_info = _resolve_tool("cxx", cxx_candidates, ["--version"], prelim_env)
    cf_info = _resolve_tool("clang-format", cf_candidates, ["--version"], prelim_env)
    ruff_info = _resolve_tool("ruff", ruff_candidates, ["--version"], prelim_env)
    mypy_info = _resolve_tool("mypy", mypy_candidates, ["--version"], prelim_env)
    emcc_info = _resolve_tool(
        "emcc", emcc_candidates, ["--version"], prelim_env, home_denied
    )

    mozc_path: Path | None = None
    for cand in mozc_candidates:
        exists, _ = _safe_exists(cand)
        if exists:
            mozc_path = cand
            break
    mozc_info = (
        ToolInfo("mozc_emacs_helper", mozc_path, "installed")
        if mozc_path is not None
        else ToolInfo(
            "mozc_emacs_helper",
            None,
            "-",
            "僅 Linux / 雲端環境支援（apt install emacs-mozc-bin）",
        )
    )

    for info in (pio_info, cxx_info, cf_info, ruff_info, mypy_info, emcc_info):
        if info.path is not None:
            folder = str(info.path.parent)
            if folder not in prepend_dirs:
                prepend_dirs.append(folder)

    child_env = base_env.copy()
    if prepend_dirs:
        child_env["PATH"] = os.pathsep.join([*prepend_dirs, base_env.get("PATH", "")])
    child_env.setdefault("PYTHONDONTWRITEBYTECODE", "1")

    tools = {
        "python": python_info,
        "pio": pio_info,
        "cxx": cxx_info,
        "clang-format": cf_info,
        "ruff": ruff_info,
        "mypy": mypy_info,
        "emcc": emcc_info,
        "node": node_info,
        "mozc": mozc_info,
    }
    return tools, child_env


def print_doctor(tools: dict[str, ToolInfo]) -> int:
    print("=== Kanade Tooling Doctor ===")
    print(f"Workspace : {ROOT}")
    print(f"Platform  : {sys.platform} ({os.name})")
    print(f"Venv      : {_venv_bin_dir()} (exists={_venv_bin_dir().is_dir()})")
    print("-" * 72)
    for key in (
        "python",
        "pio",
        "cxx",
        "clang-format",
        "ruff",
        "mypy",
        "emcc",
        "node",
        "mozc",
    ):
        info = tools[key]
        status = "OK  " if info.path is not None else "MISS"
        where = str(info.path) if info.path is not None else info.note
        print(f"[{status}] {info.name:<18} | {info.version:<30} | {where}")
    print("-" * 72)
    if tools["pio"].path is None and tools["cxx"].path is not None:
        print(
            "提示：pio 目前不可用，native-tests 將自動使用純 C++ 編譯器後援執行 12 組 Unity 測試。"
        )
    if any("沙盒" in t.note for t in tools.values()):
        print(
            "提示：偵測到沙盒隔離擋住家目錄工具；如需完整執行 pio / emcc，請以非沙盒權限重跑 check。"
        )
    if not _venv_bin_dir().is_dir():
        print(
            "提示：尚未建立專案 .venv；可執行 `python tools/check.py --bootstrap` 安裝對齊 CI 的 Linter。"
        )
    return 0


def bootstrap_venv(tools: dict[str, ToolInfo], env: dict[str, str]) -> int:
    py = tools["python"].path
    if py is None:
        print("bootstrap 失敗：找不到可用的 Python 執行檔。", file=sys.stderr)
        return 1
    req = ROOT / "tools" / "requirements-lint.txt"
    venv_root = ROOT / ".venv"
    venv_py = _venv_bin_dir() / f"python{EXE}"
    if not venv_py.is_file():
        print(f"[bootstrap] 建立虛擬環境：{venv_root}")
        subprocess.run([str(py), "-m", "venv", str(venv_root)], check=True, env=env)
    print(f"[bootstrap] 安裝 CI 對齊 Linter：{req.name}")
    subprocess.run(
        [str(venv_py), "-m", "pip", "install", "--upgrade", "-r", str(req)],
        check=True,
        env=env,
    )
    print("[bootstrap] 完成。")
    return 0


def _run_cmd(cmd: Sequence[str], env: dict[str, str]) -> tuple[int, str]:
    proc = subprocess.run(
        list(cmd),
        cwd=ROOT,
        env=env,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )
    out = "\n".join(
        part.strip() for part in (proc.stdout, proc.stderr) if part and part.strip()
    )
    return proc.returncode, out


def check_chord_map(
    tools: dict[str, ToolInfo], env: dict[str, str], fix: bool
) -> CheckResult:
    py = tools["python"].path
    if py is None:
        return CheckResult("chord-map", "SKIP", "找不到 Python")
    snapshots: dict[Path, bytes | None] = {
        path: (path.read_bytes() if path.is_file() else None)
        for path in CHORD_MAP_OUTPUTS
    }
    code, out = _run_cmd(
        [str(py), str(ROOT / "tools" / "build_chord_map_machine.py")], env
    )
    changed = [
        path.relative_to(ROOT).as_posix()
        for path, before in snapshots.items()
        if (path.read_bytes() if path.is_file() else None) != before
    ]
    if not fix and changed:
        for path, before in snapshots.items():
            if before is None:
                if path.is_file():
                    path.unlink()
            else:
                path.write_bytes(before)
    if code != 0:
        return CheckResult(
            "chord-map", "FAIL", out or "build_chord_map_machine.py 失敗"
        )
    if changed and not fix:
        joined = ", ".join(changed)
        return CheckResult(
            "chord-map",
            "FAIL",
            f"和弦表產物未同步（{joined}）；請執行 python tools/build_chord_map_machine.py",
        )
    if changed and fix:
        return CheckResult("chord-map", "PASS", f"已自動同步：{', '.join(changed)}")
    return CheckResult("chord-map", "PASS", "CSV 與機器表／chord_map.inc 同步")


def check_recipe_vectors(
    tools: dict[str, ToolInfo], env: dict[str, str]
) -> CheckResult:
    py = tools["python"].path
    if py is None:
        return CheckResult("recipe-vectors", "SKIP", "找不到 Python")
    code, out = _run_cmd([str(py), str(ROOT / "tools" / "test_recipe_vectors.py")], env)
    if code != 0:
        return CheckResult("recipe-vectors", "FAIL", out)
    last = out.splitlines()[-1] if out else "ok"
    return CheckResult("recipe-vectors", "PASS", last)


def _cpp_format_targets() -> list[str]:
    patterns = (
        "src/*.cpp",
        "src/*.h",
        "include/*.h",
        "test/*/*.cpp",
        "test/*/*.h",
        "wasm/*.cpp",
    )
    files: list[str] = []
    for pat in patterns:
        for path in sorted(ROOT.glob(pat)):
            if path.is_file():
                files.append(str(path.relative_to(ROOT)))
    return files


def check_clang_format(
    tools: dict[str, ToolInfo], env: dict[str, str], fix: bool
) -> CheckResult:
    cf = tools["clang-format"]
    if cf.path is None:
        return CheckResult(
            "clang-format",
            "SKIP",
            f"{cf.note}（建議執行 --bootstrap 安裝 clang-format==23.1.5）",
        )
    targets = _cpp_format_targets()
    args = (
        [str(cf.path), "-i", *targets]
        if fix
        else [str(cf.path), "--dry-run", "--Werror", *targets]
    )
    code, out = _run_cmd(args, env)
    if code != 0:
        return CheckResult("clang-format", "FAIL", out or "C++ 格式不符")
    ver_warn = (
        "" if "23.1.5" in cf.version else f"（注意：當前 {cf.version}，CI 為 23.1.5）"
    )
    return CheckResult("clang-format", "PASS", f"{len(targets)} 個檔案通過{ver_warn}")


def check_ruff(
    tools: dict[str, ToolInfo], env: dict[str, str], fix: bool
) -> CheckResult:
    ruff = tools["ruff"]
    if ruff.path is None:
        return CheckResult("ruff", "SKIP", f"{ruff.note}（建議執行 --bootstrap）")
    lint_cmd = [str(ruff.path), "check", *(("--fix",) if fix else ()), "tools"]
    code1, out1 = _run_cmd(lint_cmd, env)
    if code1 != 0:
        return CheckResult("ruff", "FAIL", out1)
    fmt_cmd = [str(ruff.path), "format", *(() if fix else ("--check",)), "tools"]
    code2, out2 = _run_cmd(fmt_cmd, env)
    if code2 != 0:
        return CheckResult("ruff", "FAIL", out2)
    return CheckResult("ruff", "PASS", "ruff check + format 通過")


def check_mypy(tools: dict[str, ToolInfo], env: dict[str, str]) -> CheckResult:
    mypy = tools["mypy"]
    if mypy.path is None:
        return CheckResult("mypy", "SKIP", f"{mypy.note}（建議執行 --bootstrap）")
    code, out = _run_cmd([str(mypy.path)], env)
    if code != 0:
        return CheckResult("mypy", "FAIL", out)
    last = out.splitlines()[-1] if out else "ok"
    return CheckResult("mypy", "PASS", last)


def _parse_native_src_files() -> list[Path]:
    ini = (ROOT / "platformio.ini").read_text(encoding="utf-8")
    section_at = ini.find("[env:native]")
    if section_at < 0:
        raise ValueError("platformio.ini 缺少 [env:native]")
    next_sec = ini.find("\n[env:", section_at + 1)
    block = ini[section_at:] if next_sec < 0 else ini[section_at:next_sec]
    names = re.findall(r"\+<([^>]+)>", block)
    if not names:
        raise ValueError("[env:native] 未解析到 build_src_filter 檔案")
    return [ROOT / "src" / name for name in names]


def _run_native_via_gpp(cxx: Path, env: dict[str, str]) -> CheckResult:
    unity_dir = ROOT / ".pio" / "libdeps" / "native" / "Unity" / "src"
    ajson_dir = ROOT / ".pio" / "libdeps" / "native" / "ArduinoJson" / "src"
    unity_c = unity_dir / "unity.c"
    if not unity_c.is_file() or not ajson_dir.is_dir():
        return CheckResult(
            "native-tests",
            "SKIP",
            "缺少 pio 且 .pio/libdeps/native 尚未下載 Unity / ArduinoJson",
        )

    src_files = _parse_native_src_files()
    test_mains = sorted((ROOT / "test").glob("test_*/test_main.cpp"))
    if not test_mains:
        return CheckResult("native-tests", "FAIL", "找不到 test/test_*/test_main.cpp")

    common_warnings = [
        "-Wall",
        "-Wextra",
        "-Wshadow",
        "-Wformat=2",
        "-Wundef",
        "-Wcast-qual",
        "-Werror",
    ]
    includes = [
        "-I",
        str(ROOT / "include"),
        "-I",
        str(ROOT / "test"),
        "-isystem",
        str(unity_dir),
        "-isystem",
        str(ajson_dir),
    ]

    with tempfile.TemporaryDirectory(prefix="kanade_native_") as tmp:
        tmp_dir = Path(tmp)
        unity_obj = tmp_dir / "unity.o"
        code, out = _run_cmd(
            [
                str(cxx),
                "-x",
                "c",
                "-std=gnu11",
                "-O1",
                "-isystem",
                str(unity_dir),
                "-c",
                str(unity_c),
                "-o",
                str(unity_obj),
            ],
            env,
        )
        if code != 0:
            return CheckResult("native-tests", "FAIL", f"Unity 編譯失敗：\n{out}")

        setup_c = tmp_dir / "unity_setup_stub.c"
        setup_c.write_text("void setUp(void) {}\n", encoding="utf-8")
        setup_obj = tmp_dir / "unity_setup_stub.o"
        code, out = _run_cmd(
            [
                str(cxx),
                "-x",
                "c",
                "-std=gnu11",
                "-c",
                str(setup_c),
                "-o",
                str(setup_obj),
            ],
            env,
        )
        if code != 0:
            return CheckResult("native-tests", "FAIL", f"Unity stub 編譯失敗：\n{out}")

        teardown_c = tmp_dir / "unity_teardown_stub.c"
        teardown_c.write_text("void tearDown(void) {}\n", encoding="utf-8")
        teardown_obj = tmp_dir / "unity_teardown_stub.o"
        code, out = _run_cmd(
            [
                str(cxx),
                "-x",
                "c",
                "-std=gnu11",
                "-c",
                str(teardown_c),
                "-o",
                str(teardown_obj),
            ],
            env,
        )
        if code != 0:
            return CheckResult("native-tests", "FAIL", f"Unity stub 編譯失敗：\n{out}")

        obj_files: list[str] = [str(unity_obj)]
        for src in src_files:
            obj = tmp_dir / f"src_{src.stem}.o"
            cmd = [
                str(cxx),
                "-std=gnu++17",
                "-O1",
                *common_warnings,
                "-Wmissing-declarations",
                *includes,
                "-c",
                str(src),
                "-o",
                str(obj),
            ]
            code, out = _run_cmd(cmd, env)
            if code != 0:
                return CheckResult(
                    "native-tests", "FAIL", f"{src.name} 編譯失敗：\n{out}"
                )
            obj_files.append(str(obj))

        passed = 0
        for test_main in test_mains:
            suite_name = test_main.parent.name
            test_src = test_main.read_text(encoding="utf-8")
            extra_objs: list[str] = []
            if re.search(r"\bvoid\s+setUp\s*\(", test_src) is None:
                extra_objs.append(str(setup_obj))
            if re.search(r"\bvoid\s+tearDown\s*\(", test_src) is None:
                extra_objs.append(str(teardown_obj))
            bin_path = tmp_dir / f"{suite_name}{EXE}"
            cmd = [
                str(cxx),
                "-std=gnu++17",
                "-O1",
                *common_warnings,
                *includes,
                str(test_main),
                *obj_files,
                *extra_objs,
                "-o",
                str(bin_path),
            ]
            code, out = _run_cmd(cmd, env)
            if code != 0:
                return CheckResult(
                    "native-tests", "FAIL", f"{suite_name} 編譯失敗：\n{out}"
                )
            run_code, run_out = _run_cmd([str(bin_path)], env)
            if run_code != 0:
                return CheckResult(
                    "native-tests", "FAIL", f"{suite_name} 測試失敗：\n{run_out}"
                )
            passed += 1

    return CheckResult(
        "native-tests",
        "PASS",
        f"純 C++ 後援（{cxx.name}）通過全部 {passed} 組測試套件（含 -Werror）",
    )


def check_native_tests(
    tools: dict[str, ToolInfo], env: dict[str, str], force_gpp: bool
) -> CheckResult:
    pio = tools["pio"]
    cxx = tools["cxx"]
    if not force_gpp and pio.path is not None:
        code, out = _run_cmd([str(pio.path), "test", "-e", "native"], env)
        if code == 0:
            return CheckResult("native-tests", "PASS", "pio test -e native 通過")
        return CheckResult("native-tests", "FAIL", out)
    if cxx.path is not None:
        return _run_native_via_gpp(cxx.path, env)
    return CheckResult("native-tests", "SKIP", "找不到 pio 與 g++/clang++")


def check_native_asan(tools: dict[str, ToolInfo], env: dict[str, str]) -> CheckResult:
    if IS_WINDOWS:
        return CheckResult(
            "native-asan",
            "SKIP",
            "Windows MinGW 無 ASan/UBSan runtime（由 CI Linux 驗證）",
        )
    pio = tools["pio"]
    if pio.path is None:
        return CheckResult("native-asan", "SKIP", pio.note)
    code, out = _run_cmd([str(pio.path), "test", "-e", "native_asan"], env)
    if code != 0:
        return CheckResult("native-asan", "FAIL", out)
    return CheckResult("native-asan", "PASS", "pio test -e native_asan 通過")


def check_mozc(tools: dict[str, ToolInfo], env: dict[str, str]) -> CheckResult:
    if tools["mozc"].path is None:
        return CheckResult("mozc", "SKIP", tools["mozc"].note)
    py = tools["python"].path
    if py is None:
        return CheckResult("mozc", "SKIP", "找不到 Python")
    code, out = _run_cmd([str(py), str(ROOT / "tools" / "test_mozc_chord_map.py")], env)
    if code != 0:
        return CheckResult("mozc", "FAIL", out)
    last = out.splitlines()[-1] if out else "ok"
    return CheckResult("mozc", "PASS", last)


def _wasm_sources_dirty(env: dict[str, str]) -> list[str]:
    git = shutil.which("git", path=env.get("PATH"))
    if git is None:
        return []
    code, out = _run_cmd([git, "status", "--porcelain"], env)
    if code != 0:
        return []
    touched: list[str] = []
    for line in out.splitlines():
        if len(line) < 4:
            continue
        rel = line[3:].strip().replace("\\", "/")
        if " -> " in rel:
            rel = rel.split(" -> ", 1)[1]
        if rel in WASM_SENSITIVE_PATHS:
            touched.append(rel)
    return touched


def check_wasm(
    tools: dict[str, ToolInfo], env: dict[str, str], fix: bool
) -> CheckResult:
    py = tools["python"].path
    emcc = tools["emcc"]
    node = tools["node"]
    pinned = (ROOT / "wasm" / "emsdk-version.txt").read_text(encoding="utf-8").strip()

    wasm_verified = False
    wasm_note = ""

    if py is not None and emcc.path is not None and pinned in emcc.version:
        layout_js = ROOT / "web" / "chord_wasm_layout.js"
        wasm_bin = ROOT / "web" / "chord_core.wasm"
        before_layout = layout_js.read_bytes() if layout_js.is_file() else b""
        if fix:
            code, out = _run_cmd(
                [str(py), str(ROOT / "tools" / "build_chord_wasm.py")], env
            )
            if code != 0:
                return CheckResult("wasm", "FAIL", out)
            wasm_verified = True
            wasm_note = "已重編並同步 web/chord_core.wasm"
        else:
            with tempfile.TemporaryDirectory(prefix="kanade_wasm_") as tmp:
                temp_wasm = Path(tmp) / "chord_core.wasm"
                code, out = _run_cmd(
                    [
                        str(py),
                        str(ROOT / "tools" / "build_chord_wasm.py"),
                        "--output",
                        str(temp_wasm),
                    ],
                    env,
                )
                after_layout = layout_js.read_bytes() if layout_js.is_file() else b""
                if after_layout != before_layout:
                    layout_js.write_bytes(before_layout)
                if code != 0:
                    return CheckResult("wasm", "FAIL", out)
                if (
                    after_layout != before_layout
                    or temp_wasm.read_bytes() != wasm_bin.read_bytes()
                ):
                    return CheckResult(
                        "wasm",
                        "FAIL",
                        "web/chord_core.wasm 或 chord_wasm_layout.js 與 C++ 原始碼不一致；"
                        "請執行 python tools/build_chord_wasm.py",
                    )
                wasm_verified = True
                wasm_note = f"emcc {pinned} 逐位元比對一致"
    else:
        dirty = _wasm_sources_dirty(env)
        reason = (
            f"emcc 版本不符（當前 {emcc.version}，需要 {pinned}）"
            if emcc.path is not None
            else emcc.note
        )
        if dirty:
            return CheckResult(
                "wasm",
                "FAIL",
                f"已修改 WASM 相關檔案（{', '.join(dirty)}），但無法執行 emcc 重編比對：{reason}",
            )
        wasm_note = f"略過 emcc 重編（{reason}）"

    if node.path is not None:
        code, out = _run_cmd(
            [str(node.path), str(ROOT / "tools" / "test_chord_wasm.mjs")], env
        )
        if code != 0:
            return CheckResult("wasm", "FAIL", out)
        return CheckResult("wasm", "PASS", f"{wasm_note}；node smoke ok")

    if wasm_verified:
        return CheckResult(
            "wasm", "PASS", f"{wasm_note}（略過 node smoke：{node.note}）"
        )
    return CheckResult("wasm", "SKIP", f"{wasm_note}；node：{node.note}")


def check_config_page_js(
    tools: dict[str, ToolInfo], env: dict[str, str]
) -> CheckResult:
    node = tools["node"]
    if node.path is None:
        return CheckResult("config-page-js", "SKIP", node.note)
    code, out = _run_cmd(
        [str(node.path), str(ROOT / "tools" / "test_config_page.mjs")], env
    )
    if code != 0:
        return CheckResult("config-page-js", "FAIL", out)
    last = out.splitlines()[-1] if out else "ok"
    return CheckResult("config-page-js", "PASS", last)


def check_firmware(tools: dict[str, ToolInfo], env: dict[str, str]) -> CheckResult:
    pio = tools["pio"]
    if pio.path is None:
        return CheckResult("firmware", "SKIP", pio.note)
    secrets = ROOT / "include" / "secrets.h"
    example = ROOT / "include" / "secrets.h.example"
    created_temp = False
    try:
        if not secrets.is_file() and example.is_file():
            shutil.copyfile(example, secrets)
            created_temp = True
        code, out = _run_cmd([str(pio.path), "run", "-e", "esp32-s3-devkitc-1"], env)
    finally:
        if created_temp and secrets.is_file():
            secrets.unlink()
    if code != 0:
        return CheckResult("firmware", "FAIL", out)
    return CheckResult("firmware", "PASS", "pio run -e esp32-s3-devkitc-1 通過")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Kanade 跨 AI Agent 工具診斷與統一驗證入口"
    )
    parser.add_argument(
        "--doctor",
        action="store_true",
        help="只檢查並列出所有編譯、測試與 Linter 工具狀態",
    )
    parser.add_argument(
        "--bootstrap",
        action="store_true",
        help="在專案 .venv 安裝與 CI 同版本的 clang-format / ruff / mypy",
    )
    parser.add_argument(
        "--fix",
        action="store_true",
        help="自動修正格式（clang-format / ruff）並重建和弦表與 WASM",
    )
    parser.add_argument(
        "--firmware",
        "--all",
        dest="include_firmware",
        action="store_true",
        help="一併執行 ESP32-S3 韌體完整編譯（pio run -e esp32-s3-devkitc-1）",
    )
    parser.add_argument(
        "--force-gpp-tests",
        action="store_true",
        help="強制使用純 g++/clang++ 後援模式跑 native 單元測試（驗證無 pio 環境）",
    )
    parser.add_argument(
        "--strict",
        action="store_true",
        help="除了平台專屬項目（Windows 下的 ASan / Mozc）外，任何 SKIP 皆視為失敗",
    )
    args = parser.parse_args()

    tools, child_env = discover_tools()

    if args.doctor:
        return print_doctor(tools)

    if args.bootstrap:
        rc = bootstrap_venv(tools, child_env)
        if rc != 0:
            return rc
        tools, child_env = discover_tools()
        return print_doctor(tools)

    steps: list[Callable[[], CheckResult]] = [
        lambda: check_chord_map(tools, child_env, args.fix),
        lambda: check_recipe_vectors(tools, child_env),
        lambda: check_clang_format(tools, child_env, args.fix),
        lambda: check_ruff(tools, child_env, args.fix),
        lambda: check_mypy(tools, child_env),
        lambda: check_native_tests(tools, child_env, args.force_gpp_tests),
        lambda: check_native_asan(tools, child_env),
        lambda: check_mozc(tools, child_env),
        lambda: check_wasm(tools, child_env, args.fix),
        lambda: check_config_page_js(tools, child_env),
    ]
    if args.include_firmware:
        steps.append(lambda: check_firmware(tools, child_env))

    results: list[CheckResult] = []
    print("=== Kanade Unified Verification ===")
    for step in steps:
        res = step()
        results.append(res)
        first_line = res.detail.splitlines()[0] if res.detail else ""
        print(f"[{res.status:<4}] {res.name:<15} — {first_line}")
        if res.status == "FAIL" and "\n" in res.detail:
            print(res.detail)

    platform_skips = {"native-asan", "mozc"} if IS_WINDOWS else {"mozc"}
    failed = [r for r in results if r.status == "FAIL"]
    strict_skips = [
        r
        for r in results
        if args.strict and r.status == "SKIP" and r.name not in platform_skips
    ]

    pass_n = sum(1 for r in results if r.status == "PASS")
    skip_n = sum(1 for r in results if r.status == "SKIP")
    fail_n = len(failed)
    print("-" * 72)
    print(f"Summary: {pass_n} PASS, {skip_n} SKIP, {fail_n} FAIL")
    if strict_skips:
        names = ", ".join(r.name for r in strict_skips)
        print(f"--strict 失敗：以下檢查被略過：{names}", file=sys.stderr)
        return 1
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
