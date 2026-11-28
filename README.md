# Kanade

[![ci](https://github.com/nihilatus/Kanade/actions/workflows/ci.yml/badge.svg)](https://github.com/nihilatus/Kanade/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

日文輸入用的 14 鍵和弦鍵盤，名字取自日文「奏」。

> **English** — Kanade is a 14-key chorded keyboard for Japanese input, built on an ESP32-S3. Each chord is matched against a table and sent as romaji over USB or BLE HID; the host's Japanese IME does the kana conversion. The chord engine is pure C++ with no hardware dependencies, so the same source runs in the firmware, in host unit tests, and as WebAssembly in a browser try-out page. Docs are in Traditional Chinese and written primarily for AI coding agents.
>
> **日本語** — Kanade（奏）は ESP32-S3 で動く、日本語入力用の 14 キー・コード入力キーボードです。同時押し（コード）を表と照合し、ローマ字として USB / BLE HID で送ります。かな変換はホスト側の日本語 IME が行います。コードエンジンはハードウェアに依存しない純粋な C++ で、ファームウェア・ホスト単体テスト・ブラウザ用 WebAssembly 試打ページが同じソースを共有します。ドキュメントは繁体字中国語で、主に AI コーディングエージェント向けです。

個人作品：人出主意，實作交給 AI。這份 README 優先讓後續 AI 快速對齊專案，人類讀者看上面的摘要與[文件索引](#文件索引)即可。

| | |
| --- | --- |
| 板子 | ESP32-S3-DevKitC-1 **N16R8** |
| 角色 | HID **鍵盤**（不是手把、沒有類比 stick） |
| 輸出 | 開機二選一：GPIO16 開路 = USB，接地 = BLE |
| 送出時機 | GPIO21 開路 = 全放再送，接地 = 首鍵放開就送（運行中可切） |
| 主機 | 鍵盤類型設成 Kanade 的配列（目前只實作 **JIS**），再啟用日文 IME |
| 授權 | [MIT](LICENSE) |

> [!IMPORTANT]
> **給 AI：動手前先讀三份。**
>
> - 工具診斷與統一驗證入口 → [`AGENTS.md`](AGENTS.md)
> - 已決定、不要順手改的取捨 → [`docs/design-decisions.md`](docs/design-decisions.md)
> - 想法還沒定案、不要照著開工 → [`docs/ideas.md`](docs/ideas.md)

---

## 架構

採樣、判斷、送鍵、改表分開。`chord_core` 是純邏輯：不碰 GPIO、檔案、HID，韌體、宿主測試與試打頁共用同一份。

```mermaid
flowchart LR
  csv["人編 CSV<br/>esp32-jis-chordboard-premapping.csv"] -->|"pio run 前<br/>build_chord_map_machine.py"| inc["include/chord_map.inc<br/>出廠表"]
  keys["14 GPIO"] --> buttons["buttons<br/>去彈跳 → 遮罩"]
  buttons --> chords["chords<br/>活表、比對"]
  core["chord_core<br/>純邏輯"] -.- chords
  inc --> chords
  fs["LittleFS /chords.json"] -.->|"有效時取代出廠表"| chords
  chords --> hid["hid_keyboard<br/>HostLayout"] --> link["hid_link<br/>USB 或 BLE"] --> host["主機日文 IME"]
  core -.->|"emscripten"| wasm["web/chord_core.wasm<br/>試打頁"]
  core -.-> tests["pio test -e native"]
```

- 開機：LittleFS `/chords.json` 有效 → 活表；否則出廠表。GPIO16 決定 USB 或 BLE（執行中切換會重啟）。
- 熱點關：掃描 → 判斷 → 送鍵。熱點開：不掃描、不送鍵，只服務設定頁。
- 遮罩 bit0..13 固定為 `LL LU LR LD LT0 LT1 LT2 RL RU RR RD RT0 RT1 RT2`。韌體依配方送出字元組合／功能鍵／修飾鍵複合，不做假名轉換。
- 判斷引擎的五個狀態與轉移 → [`docs/engine-state-machine.md`](docs/engine-state-machine.md)

| 該改什麼 | 看哪裡 |
| --- | --- |
| 和弦表（唯一可手改來源） | `esp32-jis-chordboard-premapping.csv` → `tools/build_chord_map_machine.py` |
| 判斷／高峰／送出時機／配方 | `include/chord_core.h`（`src/chord_match.cpp`、`src/chord_engine.cpp`、`src/chord_recipe.cpp`）；常數在 `include/settings.h` |
| 活表、比對後送鍵 | `src/chords.cpp` |
| 主機配列（目前 JIS） | `src/host_layout.cpp` |
| 腳位與行為開關 | `include/pin_map.h`、`include/mode_switches.h` |
| USB／BLE 輸出 | `src/hid_link.cpp`、`src/hid_ble.cpp`、`src/output_switch.cpp` |
| 熱點與改表 API | `src/config_server.cpp` |
| 串起來 | `src/main.cpp` |

- 為什麼是「左手行、右手段、拇指修飾」→ [`docs/chorded-kana.md`](docs/chorded-kana.md)
- 表欄位、RT0、比對規則 → [`docs/chord-map-machine.md`](docs/chord-map-machine.md)

---

## 建置

需 PlatformIO。改人表後，`pio run` 會經 `tools/prebuild_chord_map.py` 重建機器表與 `chord_map.inc`。

```bat
pio run
pio run -t upload
pio device monitor
```

燒錄走 **UART**；HID 用 **USB（OTG）**。上傳被 OTG 擋住時：按住 BOOT → 按 EN/RST → 放開 BOOT，再從 UART 重試。

只更新 CSV、不編譯：

```bat
python tools/build_chord_map_machine.py
```

一般鍵盤試打（不接板、不送 HID）：根目錄 `python -m http.server 8765`，開 <http://127.0.0.1:8765/web/>。判讀來自 `web/chord_core.wasm`（`src/chord_match.cpp`、`src/chord_engine.cpp`）；改判斷後重編：`python tools/build_chord_wasm.py`。CI 會重編並逐位元比對，忘了重編會紅。

- 硬體腳位／零件／空腳 → [`docs/pinout.md`](docs/pinout.md)、[`docs/bom.md`](docs/bom.md)、[`docs/gpio-spare.md`](docs/gpio-spare.md)
- 手機熱點改表 → 同見 pinout；`include/secrets.h` 不進 git。

---

## 驗證

送出前，下面這些在 CI 都會跑；本機能跑的先跑。可直接用單一入口自動尋路與檢查（缺少 `pio` 時會自動退回 `g++` 跑單元測試）：

```bat
.\check.cmd --doctor
.\check.cmd
.\check.cmd --all
```

Linux／macOS 或雲端環境改跑 `python3 tools/check.py`（初次可用 `--bootstrap` 在 `.venv` 安裝與 CI 同版的 Linter；詳見 [`AGENTS.md`](AGENTS.md)）。各單項對應指令如下：

| 檢查 | 指令 |
| --- | --- |
| 宿主單元測試（警告即錯誤） | `pio test -e native` |
| 同上，加 ASan／UBSan（Linux／macOS） | `pio test -e native_asan` |
| 配方向量（Python 與 C++ 共用） | `python tools/test_recipe_vectors.py` |
| Mozc 轉換回歸 | `python tools/test_mozc_chord_map.py`（需 `mozc_emacs_helper`，Ubuntu：`sudo apt-get install -y emacs-mozc-bin`） |
| C++ 格式 | `clang-format --dry-run --Werror src/*.cpp src/*.h include/*.h test/*/*.cpp test/*/*.h wasm/*.cpp` |
| Python lint／格式／型別 | `ruff check tools`、`ruff format --check tools`、`mypy` |

Mozc 回歸是近似檢查：表上羅馬字能否轉成預期假名；`kome`～`yajirushi` 只確認配方被接受，不比對符號 label。實機大改後照 [`docs/device-acceptance.md`](docs/device-acceptance.md) 跑一輪。

---

## 文件索引

| 文件 | 用途 |
| --- | --- |
| [`docs/design-decisions.md`](docs/design-decisions.md) | 已決定、目前維持（改韌體前先讀） |
| [`docs/ideas.md`](docs/ideas.md) | 未定案想法；有空 `答：` 的不要開工 |
| [`docs/engine-state-machine.md`](docs/engine-state-machine.md) | 判斷引擎的狀態與轉移 |
| [`docs/chord-map-machine.md`](docs/chord-map-machine.md) | 人和機器表、比對、送出 |
| [`docs/chorded-kana.md`](docs/chorded-kana.md) | 假名和弦設計骨架 |
| [`docs/playing.md`](docs/playing.md) | 指法與打字習慣 |
| [`docs/pinout.md`](docs/pinout.md) | 腳位、熱點、開關 |
| [`docs/device-acceptance.md`](docs/device-acceptance.md) | 實機驗收 |
| [`docs/history.md`](docs/history.md) | 演進紀錄 |
