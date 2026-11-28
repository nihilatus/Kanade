# AI Agent 協作與驗證規範（AGENTS.md）

這份文件是所有參與 Kanade 的 AI Agent（Antigravity、Cursor、VS Code Copilot、Claude Code、雲端 Linux Agent 等）共用的作業標準。

## 1. 動手前必讀

1. [`docs/design-decisions.md`](docs/design-decisions.md)：**已定案的設計取捨**。使用者沒改口前，不要順手「修好」或換套件。
2. [`docs/ideas.md`](docs/ideas.md)：**尚未定案的想法**。`答：` 還是空白的項目不要開工，也不要抄進待辦。
3. [`README.md`](README.md)：架構分工、硬體開關與資料流總覽。

---

## 2. 單一驗證與工具診斷入口（不要自己猜指令）

本專案已提供自動尋路、對齊 GitHub Actions CI、且支援免 PlatformIO 後援測試的統一腳本：

| 平台 | 診斷可用工具 | 執行標準檢查（對齊 CI） | 含韌體完整編譯 | 自動排版與同步產物 |
| --- | --- | --- | --- | --- |
| **Windows** | `.\check.cmd --doctor` | `.\check.cmd` | `.\check.cmd --all` | `.\check.cmd --fix` |
| **Linux / macOS** | `python3 tools/check.py --doctor` | `python3 tools/check.py` | `python3 tools/check.py --all` | `python3 tools/check.py --fix` |

- 第一次在新環境若缺 Linter（`clang-format` / `ruff` / `mypy`），可執行 `.\check.cmd --bootstrap`（或 `python3 tools/check.py --bootstrap`）在專案 `.venv` 安裝與 CI 鎖定同版的工具。

---

## 3. 各環境差異與沙盒（Sandbox）處理原則

1. **禁止直接呼叫 `WindowsApps\python.exe`**：
   Windows 上請一律走 `.\check.cmd` 或 `.venv\Scripts\python.exe`。`check.cmd` 與 `tools/check.py` 會自動避開 Microsoft Store 假捷徑，並自動尋找 `.venv`、`~/.platformio/penv`、`~/emsdk` 與 WinLibs `g++`。
2. **終端機沙盒阻擋家目錄時**：
   - 部分 Agent 預設沙盒會阻擋專案外的 `~/.platformio`、`~/emsdk`、`AppData\Local\Python`（`--doctor` 會提示受沙盒阻擋）。
   - 即使在最嚴格的沙盒下，直接執行 `.\check.cmd` 也會自動退回 `tools/test_native_gpp.ps1`，用系統 `g++` 跑完 12 組 Unity 單元測試（含 `-Werror` 與 `-Wmissing-declarations`）。**嚴禁因為找不到 `pio` 就跳過測試。**
   - 收工前，若 Agent 支援申請非沙盒權限（例如 `BypassSandbox` / Escalated permissions），請以非沙盒權限跑一次 `.\check.cmd`（改動硬體／ESP32 層時跑 `.\check.cmd --all`），把 Linter、WASM 比對與 PlatformIO 全部驗過。
3. **跨平台專屬項目**：
   - `native-asan`（ASan / UBSan）與 `mozc`（`mozc_emacs_helper`）僅支援 Linux（如 GitHub Actions 或雲端 Linux Agent）；Windows 本機顯示 `[SKIP]` 為正常現象。雲端 Linux Agent 若具備環境應確保通過。

---

## 4. 修改對應必跑檢查

| 修改範圍 | 必做動作與原因 |
| --- | --- |
| `esp32-jis-chordboard-premapping.csv` | 唯一可手改的和弦表來源；**不可直接手改** `data/chord_map.machine.csv` 或 `include/chord_map.inc`。改完執行 `python tools/build_chord_map_machine.py`（或 `.\check.cmd --fix`）。 |
| `src/chord_match.cpp`、`src/chord_engine.cpp`、`src/chord_timing.cpp`、`include/chord_core.h`、`wasm/*` | CI 會以 `wasm/emsdk-version.txt` 指定的 `emcc` 重編並與 `web/chord_core.wasm` **逐位元比對**。改動後務必執行 `python tools/build_chord_wasm.py` 並通過 `node tools/test_chord_wasm.mjs`。 |
| `src/*`、`include/*`、`test/*`、`wasm/*` | 必須通過 `clang-format`（CI 鎖定 `23.1.5`）與 `native-tests`（`-Wall -Wextra -Werror`，且 `src/` 啟用 `-Wmissing-declarations`）。純邏輯請放在 `chord_core` 並補單元測試。 |
| `tools/*.py` | 必須通過 `ruff check tools`、`ruff format --check tools` 與 `mypy`（`strict = true`，見 `pyproject.toml`）。 |
| ESP32 硬體層（`buttons`、`hid_*`、`config_server`、`main.cpp` 等） | `native-tests` 不編譯 Arduino 相依層，收工前必須執行 `.\check.cmd --all`（即 `pio run -e esp32-s3-devkitc-1`）確認韌體可過編譯。 |

---

## 5. 收工回報要求

向使用者回報完成前，請附上 `.\check.cmd`（或 `python3 tools/check.py`）的結果摘要，清楚列出哪些項目 `PASS`、哪些項目因平台或沙盒限制為 `SKIP`（例如 Windows 下的 `native-asan`、`mozc`），不要在未執行驗證的情況下宣稱修改完成。
