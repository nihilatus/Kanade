#pragma once

#include <stdint.h>

#include "output_policy.h"

// USB or BLE keyboard reports. The recipe queue stays in hid_keyboard.cpp.
// USB uses Arduino USBHIDKeyboard. BLE uses the built-in NimBLE HID service
// and does not call Keyboard.begin(), so the OTG port is not a keyboard.
// Bonds stay in the BLE stack's own NVS. This module does not write the
// output mode and does not delete bonds.

// False when BLE init or advertising fails, or when USB is requested after a
// closed boot sample. An open sample starts USB and returns true.
bool hid_link_begin(OutputMode mode);
bool hid_link_ready();
// USB: the HID endpoint can take another report. BLE: the host is subscribed
// and the previous notification has been handed to the controller.
// Bluedroid has no transmit-complete event, so subscribed is enough there.
bool hid_link_can_send();
// One-shot. BLE disconnect or lost subscription, or USB lost its mount.
// The queued chord is not replayed. The caller keeps a single release-all
// until that empty report is accepted.
bool hid_link_take_drop();
// Sent: the stack accepted the report. Do not wait for the host to read it.
// Retry: the stack did not take it. The caller keeps the event at the head.
// Skip: this byte has no key, or the six key slots are full. Count it and
// move on. A following release-all is still sent.
enum class HidSend : uint8_t { Retry = 0, Sent, Skip };

HidSend hid_link_press(uint8_t code);
HidSend hid_link_press_raw(uint8_t code);
HidSend hid_link_release_all();
