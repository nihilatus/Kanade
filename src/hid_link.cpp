#include "hid_link.h"

#include <string.h>

#include "USB.h"
#include "USBHIDKeyboard.h"
#include "class/hid/hid_device.h"

#include "hid_ble.h"
#include "host_layout.h"
#include "output_switch.h"

// app_main() calls USB.begin() before setup() when CDC is on. TinyUSB refuses
// a HID device added after that. This constructor runs first and registers the
// USB keyboard only when the latched boot level is open. A closed pin is BLE:
// leave HID off so the OTG port does not enumerate as a keyboard.
static USBHIDKeyboard *g_usb_keys = nullptr;

struct UsbKeyboardEarly {
  UsbKeyboardEarly() {
    if (!output_switch_boot_closed()) g_usb_keys = new USBHIDKeyboard();
  }
};

static UsbKeyboardEarly g_usb_early;

static USBHIDKeyboard &usb_keys() { return *g_usb_keys; }

// Local report. USBHIDKeyboard::press waits inside SendReport and still
// returns 1 when that wait fails, so the queue does not use press().
struct UsbKeys {
  uint8_t modifiers;
  uint8_t keys[6];
};

struct LinkState {
  OutputMode mode = OutputMode::Usb;
  bool begun = false;
  bool usb_mounted = false;
  bool usb_drop = false;
  UsbKeys usb_report{};
};

static LinkState g_link;

static void usb_begin() {
  if (g_usb_keys == nullptr) return;
  // ASCII goes through the active HostLayout. Only JIS is implemented.
  // a–z and the digits share usages with a US keyboard; the characters this
  // table actually sends that do not are '[' (0x30) and ']' (0x31).
  // Shift+8 / Shift+9 become （ ） when the host keyboard type matches
  // Kanade's layout. The USB country code stays unset: it does not switch
  // the host layout. Set the host keyboard type to Kanade's layout.
  // Hankaku (0x35), Henkan (0x8A), Muhenkan (0x8B), and Kana (0x88) are
  // pressRaw usages Windows maps under that keyboard type. Eisuu is LANG2
  // (0x91), which macOS uses for 英数 and Windows often ignores.
  // The stock keyboard descriptor already declares usages 0–255.
  USB.VID(0x303A);  // Espressif
  USB.PID(0x4004);  // local prototype — change before shipping
  USB.productName("Kanade");
  USB.manufacturerName("Kanade");
  USB.serialNumber("kanade-1");
  usb_keys().begin(kLayoutJis.ascii);
  USB.begin();
}

bool hid_link_begin(OutputMode mode) {
  if (g_link.begun) return true;
  g_link.mode = mode;
  if (mode == OutputMode::Usb) {
    if (g_usb_keys == nullptr) return false;
    usb_begin();
    g_link.begun = true;
    return true;
  }
  if (!hid_ble_begin()) return false;
  g_link.begun = true;
  return true;
}

bool hid_link_ready() {
  if (!g_link.begun) return false;
  if (g_link.mode == OutputMode::Usb) return static_cast<bool>(USB);
  return hid_ble_ready();
}

bool hid_link_can_send() {
  if (!hid_link_ready()) return false;
  if (g_link.mode == OutputMode::Usb) return tud_hid_ready();
  return hid_ble_can_send();
}

static void note_usb_mount() {
  if (!g_link.begun || g_link.mode != OutputMode::Usb || g_usb_keys == nullptr) return;
  const bool mounted = static_cast<bool>(USB);
  if (g_link.usb_mounted && !mounted) g_link.usb_drop = true;
  g_link.usb_mounted = mounted;
}

bool hid_link_take_drop() {
  note_usb_mount();
  if (!g_link.begun) return false;
  if (g_link.mode == OutputMode::Usb) {
    if (!g_link.usb_drop) return false;
    g_link.usb_drop = false;
    return true;
  }
  return hid_ble_take_drop();
}

// Queue the report and return. Timeout 0: do not take the completion
// semaphore. The next poll waits on tud_hid_ready() instead of blocking
// the key scan for the host's interval.
static HidSend usb_submit() {
  if (!tud_hid_n_ready(0)) return HidSend::Retry;
  hid_keyboard_report_t report{};
  report.modifier = g_link.usb_report.modifiers;
  memcpy(report.keycode, g_link.usb_report.keys, 6);
  uint8_t id = HID_REPORT_ID_KEYBOARD;
  if (tud_hid_n_get_protocol(0) == HID_PROTOCOL_BOOT) id = 0;
  if (!tud_hid_n_report(0, id, &report, sizeof(report))) return HidSend::Retry;
  return HidSend::Sent;
}

static bool usb_slot_free(uint8_t usage) {
  if (usage == 0 || usage >= 0xA5) return true;
  for (uint8_t slot : g_link.usb_report.keys) {
    if (slot == usage || slot == 0) return true;
  }
  return false;
}

static HidSend usb_place(uint8_t usage) {
  if (usage >= 0xE0 && usage < 0xE8) {
    g_link.usb_report.modifiers = static_cast<uint8_t>(g_link.usb_report.modifiers |
                                                       (1u << (usage - 0xE0)));
  } else if (usage != 0 && usage < 0xA5) {
    bool found = false;
    for (uint8_t slot : g_link.usb_report.keys) {
      if (slot == usage) {
        found = true;
        break;
      }
    }
    if (!found) {
      bool placed = false;
      for (uint8_t &slot : g_link.usb_report.keys) {
        if (slot == 0) {
          slot = usage;
          placed = true;
          break;
        }
      }
      if (!placed) return HidSend::Skip;
    }
  } else if (g_link.usb_report.modifiers == 0) {
    return HidSend::Skip;
  }
  return usb_submit();
}

static HidSend usb_press(uint8_t code) {
  const LayoutPress key = layout_resolve_press(&kLayoutJis, code);
  if (!key.present) return HidSend::Skip;
  if (!usb_slot_free(key.usage)) return HidSend::Skip;
  g_link.usb_report.modifiers = static_cast<uint8_t>(g_link.usb_report.modifiers | key.modifiers);
  return usb_place(key.usage);
}

HidSend hid_link_press(uint8_t code) {
  if (!hid_link_ready()) return HidSend::Retry;
  if (g_link.mode == OutputMode::Usb) return usb_press(code);
  return hid_ble_press(code);
}

HidSend hid_link_press_raw(uint8_t code) {
  if (!hid_link_ready()) return HidSend::Retry;
  if (g_link.mode == OutputMode::Usb) {
    if (!usb_slot_free(code)) return HidSend::Skip;
    return usb_place(code);
  }
  return hid_ble_press_raw(code);
}

HidSend hid_link_release_all() {
  if (!g_link.begun) return HidSend::Retry;
  if (g_link.mode == OutputMode::Usb) {
    if (!hid_link_ready()) return HidSend::Retry;
    memset(&g_link.usb_report, 0, sizeof(g_link.usb_report));
    return usb_submit();
  }
  return hid_ble_release_all();
}
