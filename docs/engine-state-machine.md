# 判斷引擎狀態機

`chord_engine_step()`（[`src/chord_engine.cpp`](../src/chord_engine.cpp)）每一圈收一次去彈跳後的遮罩，決定這圈要不要送出一組和弦。這份把 `ChordPhase` 的五個狀態畫出來，方便對照程式與測試。行為以程式為準；兩者不一致時，改這份，不是改程式。

為什麼這樣設計（嚴格比對、兩種送出時機）→ [設計取捨](design-decisions.md) 第 2 節。

## 名詞

| 名詞 | 意思 |
| --- | --- |
| 遮罩 | 這一圈按著的鍵，bit0..13 |
| 高峰 `peak` | 這次按住期間鍵數最多的遮罩；同樣多時留較晚的那個 |
| 送出 | `ChordStep.fire = true`，`fire_mask` 是要拿去比對、送鍵的高峰 |
| 同一組 | 新遮罩是高峰的子集或超集（`release_guard_same_chord`） |
| release guard | `timing.release_guard_ms`，出廠 10 ms（`kChordReleaseGuardMs`） |
| bounce 視窗 | `chord_timing_bounce_from()` = 執行中的 debounce + (`kChordBounceMs` − `kChordDebounceMs`)，出廠 8 + 2 = 10 ms |

## 全放再送（`ChordFireMode::ReleaseAll`，GPIO21 開路）

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Holding: 遮罩非空，高峰 = 遮罩
  Holding --> Holding: 遮罩非空，更新高峰
  Holding --> ReleaseGuard: 遮罩全空，開始計時
  ReleaseGuard --> Holding: bounce 視窗內又按下同一組，併回高峰
  ReleaseGuard --> Holding: 其他按下，送出舊高峰，新高峰 = 遮罩
  ReleaseGuard --> Idle: 全空滿 release guard，送出高峰
```

## 首鍵放開就送（`ChordFireMode::FirstUp`，GPIO21 接地）

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Holding: 遮罩非空，高峰 = 遮罩
  Holding --> Holding: 高峰的鍵都還按著，更新高峰
  Holding --> Draining: 高峰有鍵放開但還有鍵按著，送出高峰
  Holding --> Suppress: 高峰有鍵放開且全空，送出高峰
  Draining --> Suppress: 全空
  Suppress --> Idle: 連續全空滿 bounce 視窗
  Suppress --> Holding: 按下的不是剛送出那組
  Suppress --> Holding: 全空已滿 bounce 視窗後再按，含同一組
  Suppress --> Suppress: bounce 視窗內同一組，視為彈跳
```

`Draining` 不看新按下的鍵：高峰送出後，要等全部放開才接下一組。`Suppress` 只吞剛送出那組（`spent`）的彈跳，別的和弦立即開始。

## 執行中切換送出時機

`chord_engine_set_mode()`：在 `ReleaseGuard` 等待時切到 `FirstUp`，立即送出等待中的高峰並進入 `Suppress`。其他狀態只換模式，不送出。切到 `ReleaseAll` 不會送出。

## 連射與喚醒時間

連射不在 `ChordPhase` 裡，而是疊在上面的 `ChordRepeat`（`Idle → Watching → Sent → Repeating`），只在 `Holding` 而且該列 `repeat=allow` 時前進：按住 50 ms（`kChordRepeatSettleMs`）先送一次，400 ms（`repeat_delay_ms`）後開始每 33 ms（`repeat_interval_ms`）送一次。放開時引擎那一次送出若與已送的連射同組，會被 `swallow_fire` 吞掉，不會多打一次。

`chord_dispatch_step()` 把兩者合起來，回傳這圈要送的遮罩（最多兩個）與下次需要醒來的絕對時間 `wake_ms`。

## 時間比較

所有時間是呼叫端的 `uint32_t` 毫秒時鐘（韌體是 `millis()`）。到期判斷一律用差值 `now_ms - since` 或 `static_cast<int32_t>(at - now_ms)`，所以約 49.7 天的溢位不會讓狀態卡住。

## 對應測試

`test/test_chord_engine/test_main.cpp` 的測試名稱就是這些轉移，例如：

| 轉移 | 測試 |
| --- | --- |
| Holding → ReleaseGuard → Idle | `test_release_mode_waits_ten_ms` |
| ReleaseGuard → Holding（併回） | `test_repress_inside_guard_merges` |
| ReleaseGuard → Holding（送舊開新） | `test_different_chord_inside_guard_sends_both` |
| Holding → Draining → Suppress | `test_first_up_fires_then_drains` |
| Draining 不接新鍵 | `test_first_up_draining_ignores_presses` |
| set_mode 在 ReleaseGuard | `test_switch_to_first_during_guard_sends` |
