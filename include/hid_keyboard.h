#pragma once

#include <Arduino.h>

#include "output_policy.h"

// USB or BLE HID keyboard (6KRO). USB is Arduino USBHIDKeyboard. BLE is the
// built-in HID-over-GATT keyboard and is started only for a BLE boot with the
// config AP down. One boot runs one transport.
// ASCII uses the active HostLayout. Only JIS is implemented. Romaji letters
// match a US keyboard; '[' and ']' do not. The PC Japanese IME converts
// romaji. Henkan, Muhenkan, and Kana are raw usages inside the stock
// descriptor (usages 0–255). Windows maps those once its keyboard type
// matches Kanade's layout. Eisuu (LANG2, 0x91) is the macOS 英数 key;
// Windows often ignores it. The USB country code stays unset; it does not
// select that layout. Set the host keyboard type to Kanade's layout.
// Product presents as a keyboard — not a gamepad.
//
// Recipes are queued. hid_keyboard_poll() submits at most one report when it
// is due and does not wait for the host to read it. A busy endpoint, a BLE
// notify still in flight, or a rejected submit leaves that report queued.

// USB or BLE, chosen by the boot-time output switch. Does not start the other
// transport. False from a failed BLE start leaves the keyboard not ready.
bool hid_keyboard_begin(OutputMode mode);
bool hid_keyboard_ready();
void hid_keyboard_poll();

// Drop queued keystrokes and keep one release-all until the stack accepts it.
// Does not count as a dropped recipe. Call when the AP comes up, the output
// switch asks for a restart, or the link drops. The recipe is not replayed.
void hid_keyboard_silence();

// True while that release-all is still queued. loop() keeps polling it while
// the AP is up or chord input is not armed, and does not scan or send chords.
bool hid_keyboard_release_pending();

// Type an ASCII/romaji string (a–z, space, punctuation the active layout maps).
// Each character is its own press report, a gap, then release. Keyboard.write()
// would send both reports before a ~10 ms host poll, so a repeat such as "nn"
// can collapse into one key. A byte at 0x80 or above is refused: Keyboard.press()
// treats that range as a modifier or a non-printing key. Queued; does not block.
void hid_type_romaji(const char *text);

// Space-separated recipe from the chord table:
//   "nn" "kome"     each character as a key
//   "Shift+1"       modifiers plus one key, then release
//   "+"             the plus character; "Shift++" is Shift and plus
//   "Backspace"     named HID key (also Space, Enter, Esc, [ESC], arrows)
//   "Henkan"        raw HID usage (Hankaku, Muhenkan, Kana, Delete, F1–F12, …)
// An unrecognized token is skipped and the rest is typed. Skip storage keeps
// the first kChordSkipCap tokens; further skips are counted and the rest of
// the recipe is still typed. A token that does not fit in the event buffer
// drops the whole recipe. hid_print_drops() counts recipes refused for
// parse/layout/romaji reasons, tokens skipped, batches refused because the
// HID queue was full, and sends refused because the host was not ready.
// Not reentrant: the parser buffer is owned by this module. Call only from loop().
// If a previous recipe is still playing, this one is appended after a
// release-all so a modifier cannot leak into the next chord.
void hid_type_recipe(const char *recipe);

// Queued helpers. They join the same timeline as recipes.
void hid_tap_key(uint8_t keycode);
void hid_release_all();

// Totals since boot, on UART0 and USB CDC. Serial command `drops` prints
// recipes, tokens, queue_full, and not_ready. Host-not-ready drops are not
// replayed; a full queue drops the whole batch.
void hid_print_drops();
