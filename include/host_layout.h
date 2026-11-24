#pragma once

#include <stddef.h>
#include <stdint.h>

#include "chord_core.h"

// Host keyboard layout, applied to a parsed recipe before HID reports.
// The chord table stays as written. kLayoutUs exists and is not selected.
// The active layout is still kLayoutJis: hid_keyboard, hid_link, and hid_ble
// pass that table. JIS rewrite lists are empty. US rewrites Shift+8 and Shift+9.
//
// ascii is 128 bytes in Arduino's layout encoding: bit 7 means Shift,
// the low 7 bits are a HID Keyboard usage. 0 means the character has no key.
// USBHIDKeyboard::press() still folds an ASCII byte so Shift and the key
// share one report. begin() receives this table.
//
// usages replace one raw HID usage with another (Henkan and the other
// JIS-only keys). combos replace one modifier chord plus one plain
// character, which is how Shift+8 stays a key combo rather than the
// character "（". Output modifiers are emitted Shift, Ctrl, Alt, Gui.
// Kana conversion stays on the host IME.

static constexpr uint8_t kLayoutShiftBit = 0x80;

static constexpr uint8_t kLayoutModShift = 0x01;
static constexpr uint8_t kLayoutModCtrl = 0x02;
static constexpr uint8_t kLayoutModAlt = 0x04;
static constexpr uint8_t kLayoutModGui = 0x08;

struct LayoutUsageRewrite {
  uint8_t from;
  uint8_t to;
};

struct LayoutComboRewrite {
  uint8_t mods;
  uint8_t key;
  uint8_t mods_out;
  uint8_t key_out;
};

// A character whose HID usage does not fit in the 7-bit ascii byte.
// Bit 7 of that byte is already Shift, so Yen (0x89) and Ro (0x87) live here.
struct LayoutRawPress {
  uint8_t ascii;
  uint8_t usage;
  bool shift;
};

struct HostLayout {
  const char *name;
  const uint8_t *ascii;
  const LayoutUsageRewrite *usages;
  size_t usage_count;
  const LayoutComboRewrite *combos;
  size_t combo_count;
  const LayoutRawPress *raw;
  size_t raw_count;
};

extern const uint8_t kLayoutJisAscii[128];
extern const HostLayout kLayoutJis;
extern const uint8_t kLayoutUsAscii[128];
extern const HostLayout kLayoutUs;

struct LayoutFold {
  uint8_t usage;
  bool shift;
  bool present;
};

// False present when layout is null, ascii is out of range, or the table entry is 0.
LayoutFold layout_fold_ascii(const HostLayout *layout, unsigned char ascii);

// One press() byte, resolved the way USBHIDKeyboard::press folds it, plus any
// LayoutRawPress row. present is false when the layout has no key for it.
// modifiers are report bits (left shift is 0x02, right alt is 0x40). usage 0
// with modifiers set is a modifier-only report.
struct LayoutPress {
  bool present;
  uint8_t usage;
  uint8_t modifiers;
};

LayoutPress layout_resolve_press(const HostLayout *layout, uint8_t code);

// Copy events, applying usage and combo rewrites. False when layout or
// out_count is null, or when the rewritten events do not fit in out_cap.
// An empty rewrite list leaves the events unchanged.
bool layout_apply(const HostLayout *layout, const ChordEvent *in, size_t count, ChordEvent *out,
                  size_t out_cap, size_t *out_count);
