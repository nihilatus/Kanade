#pragma once

#include <stddef.h>
#include <stdint.h>

// Every tunable number lives here. Change the value, then rebuild.
// GPIO assignments stay in include/pin_map.h.
// USB VID/PID stay in src/hid_keyboard.cpp.
// SSID, passphrase, and WIFI_API_TOKEN stay in include/secrets.h.
// Send timing follows the GPIO switch, not a stored value.
// No Arduino types: host tests and the practice-page wasm include this too.

// --- Key timing ---
// Factory defaults. The hotspot can store another debounce, release guard,
// repeat delay, and repeat interval; clearing that store returns these.
// The running bounce window is that debounce plus (kChordBounceMs - kChordDebounceMs).
// How long a raw GPIO level must hold before the chord mask changes.
// Raise this when a noisy switch splits one chord or repeats a key.
static constexpr uint8_t kChordDebounceMs = 8;
// ReleaseAll waits this long after the debounced mask stays empty.
// Raise this when a release bounce sends the chord twice.
static constexpr uint32_t kChordReleaseGuardMs = 10;
// A subset or superset of the peak is the same chord only until this gap.
// The engine sees debounced edges, so a contact that re-closes as the release
// is accepted shows up about one debounce later. The practice page has no
// GPIO debounce; rolls of 15 ms already clear the guard, and 1–9 ms drops a
// nested chord such as あ after か. This value keeps that bounce and still
// splits a nested mask that arrives with the guard already elapsed.
static constexpr uint32_t kChordBounceMs = 10;
static_assert(kChordBounceMs > kChordDebounceMs,
              "bounce window must cover a debounced return");
static_assert(kChordBounceMs <= kChordReleaseGuardMs,
              "nested chords must split once the release guard has elapsed");
// Gap after one HID report before the next report in a recipe may go out.
// Raise this when the host merges a repeated letter such as "nn" into one key.
static constexpr uint8_t kChordTapGapMs = 12;
// Stored on a modifier press that has no gap of its own (sent immediately
// before the main key). Plain Write strokes substitute kChordTapGapMs if 0.
static constexpr uint8_t kChordGapNone = 0;
// Rows with ChordRule::repeat: first tap after the peak stops growing, then
// repeat. The delay is measured from the same moment as the settle. One poll
// sends at most one tap, so a late poll does not catch up.
// These three replace the host's key-repeat rate for repeat=allow rows.
static constexpr uint16_t kChordRepeatSettleMs = 50;
static constexpr uint16_t kChordRepeatDelayMs = 400;
static constexpr uint8_t kChordRepeatIntervalMs = 33;
static_assert(kChordRepeatDelayMs > kChordRepeatSettleMs,
              "repeat starts after the first tap");
static_assert(kChordRepeatIntervalMs > kChordTapGapMs * 2,
              "repeat gap must outlast one press and release");

// --- Recipe and table capacity ---
// Chord keys. Bit i of the mask is key i, order LL LU LR LD LT0 LT1 LT2
// RL RU RR RD RT0 RT1 RT2. GPIO numbers for that order live in pin_map.h.
static constexpr int kChordKeyCount = 14;
// Events stored for one recipe. A recipe that does not fit is not sent.
static constexpr size_t kChordRecipeCap = 96;
// Skipped tokens whose text is kept. Further skips are counted without text.
static constexpr size_t kChordSkipCap = 32;
// One output field, in bytes. A longer token is a too_long skip, not a send.
// The config page's output box must use this same limit.
static constexpr size_t kChordTokenMax = 63;
// Bytes of a skipped token kept for the log, not counting the NUL.
static constexpr size_t kChordSkipText = 23;
// Kana column of a saved row, in bytes.
static constexpr size_t kKanaMax = 47;
// Live table rows, including the factory copy. The practice page uses
// kChordWasmRuleCap instead: that page is not limited by the device pool.
static constexpr size_t kChordsMaxRows = 256;
// Largest chords.json the config AP will parse.
static constexpr size_t kChordsJsonMax = 48 * 1024;
// PSRAM pool for the live table's kana and output strings.
static constexpr size_t kPoolSize = 30 * 1024;
// HID reports waiting to be sent. The last slot is only for release-all.
static constexpr size_t kQueueCap = 192;
// Longest romaji string hid_type_romaji will queue, in bytes.
static constexpr size_t kRomajiMax = 80;
static_assert(kRomajiMax <= kChordRecipeCap, "romaji shares the recipe stroke buffer");
// Rules the practice page may load. Larger than the device table on purpose.
static constexpr uint32_t kChordWasmRuleCap = 512;

// --- Hotspot ---
// SoftAP address. kConfigOrigin must be "http://" plus these four octets.
static constexpr uint8_t kApIp0 = 192;
static constexpr uint8_t kApIp1 = 168;
static constexpr uint8_t kApIp2 = 4;
static constexpr uint8_t kApIp3 = 1;
static constexpr char kConfigOrigin[] = "http://192.168.4.1";

constexpr int settings_read_octet(const char *text, size_t &index) {
  int value = 0;
  int digits = 0;
  while (text[index] >= '0' && text[index] <= '9') {
    value = value * 10 + (text[index] - '0');
    ++index;
    ++digits;
    if (digits > 3 || value > 255) return -1;
  }
  if (digits == 0) return -1;
  return value;
}

constexpr bool settings_origin_matches_ip() {
  const char *text = kConfigOrigin;
  const char prefix[] = "http://";
  size_t index = 0;
  for (size_t i = 0; prefix[i] != '\0'; ++i) {
    if (text[index++] != prefix[i]) return false;
  }
  const int o0 = settings_read_octet(text, index);
  if (o0 < 0 || text[index++] != '.') return false;
  const int o1 = settings_read_octet(text, index);
  if (o1 < 0 || text[index++] != '.') return false;
  const int o2 = settings_read_octet(text, index);
  if (o2 < 0 || text[index++] != '.') return false;
  const int o3 = settings_read_octet(text, index);
  if (o3 < 0 || text[index] != '\0') return false;
  return o0 == kApIp0 && o1 == kApIp1 && o2 == kApIp2 && o3 == kApIp3;
}
static_assert(settings_origin_matches_ip(), "kConfigOrigin must be http:// plus kApIp");

// Shared by the Wi-Fi switch and the output switch.
// Longer than key debounce so a contact bounce does not flap the radio
// or request an output-mode restart.
// A key still down this long after boot or after the AP drops is stuck.
// The other keys arm, and the stuck bits stay out of the chord until each
// one is seen up.
static constexpr uint32_t kInputArmTimeoutMs = 1000;

static constexpr uint32_t kSwitchDebounceMs = 50;
static_assert(kSwitchDebounceMs > kChordDebounceMs,
              "switch debounce must outlast a key bounce");
// Bytes moved on one config_server_poll. A slow client must not delay
// noticing the switch open, stop_ap / restart, or serial commands.
static constexpr size_t kHttpSlice = 512;
// Drop a config connection that makes no progress for this long.
static constexpr uint32_t kHttpStallMs = 5000;
// Request header block. A larger block is rejected.
static constexpr size_t kHttpHeaderMax = 1536;
// Body bytes discarded before answering. A normal save is under kChordsJsonMax.
static constexpr long kDrainMax = 256 * 1024;
static_assert(kChordsJsonMax < static_cast<size_t>(kDrainMax),
              "a chord save must fit under the drain cap");
// POST /api/fire body. The switch decides the mode, so the body is ignored.
static constexpr size_t kFireBodyMax = 256;
// POST /api/timing body. Four millisecond fields.
static constexpr size_t kTimingBodyMax = 256;
