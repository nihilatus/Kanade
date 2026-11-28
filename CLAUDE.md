# Claude Code 專案指引

請先完整閱讀並遵守 [`AGENTS.md`](AGENTS.md)、[`docs/design-decisions.md`](docs/design-decisions.md) 與 [`docs/ideas.md`](docs/ideas.md)。

- **環境診斷**：`.\check.cmd --doctor`（Windows）或 `python3 tools/check.py --doctor`（Linux / macOS）
- **標準驗證**：`.\check.cmd`（Windows）或 `python3 tools/check.py`（Linux / macOS）
- **含韌體建置驗證**：`.\check.cmd --all` 或 `python3 tools/check.py --all`

若沙盒擋住家目錄下的 `~/.platformio` 或 `~/emsdk`，請請求非沙盒權限執行 `.\check.cmd`，或至少確認內建 `g++` 單元測試後援通過，不可直接略過測試。
