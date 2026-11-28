# GitHub Copilot Instructions for Kanade

1. 動手前請先閱讀 [`AGENTS.md`](../AGENTS.md)、[`docs/design-decisions.md`](../docs/design-decisions.md) 與 [`docs/ideas.md`](../docs/ideas.md)。
2. 執行編譯、測試與格式檢查時，請統一透過 `.\check.cmd`（Windows）或 `python3 tools/check.py`（Linux / macOS）；可先執行 `--doctor` 查看當前環境工具狀態。
3. 若環境中無 PlatformIO（`pio`），`tools/check.py` 與 `check.cmd` 會自動退回使用 `g++` / `clang++` 編譯並執行全部 12 組 Unity 單元測試，請勿跳過測試。
4. 變更 `src/chord_match.cpp`、`src/chord_engine.cpp`、`src/chord_timing.cpp`、`include/chord_core.h` 或 `wasm/*` 時，務必以 `wasm/emsdk-version.txt` 指定版本執行 `python tools/build_chord_wasm.py` 更新 `web/chord_core.wasm`。
