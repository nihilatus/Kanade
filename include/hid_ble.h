#pragma once

#include <stdint.h>

#include "hid_link.h"

// BLE HID keyboard. Call only for a BLE boot whose config AP is down.
// Just Works bonding (no display). Keys are stored by NimBLE, not by this file.
// Ready means a host is connected and has subscribed to the input report.
// A disconnect or an unsubscription asks hid_keyboard to drop the queue and
// release modifiers. Reports typed while not ready are not replayed.
// On NimBLE, can_send is false while a notification is still in flight.
// A completion that never arrives is dropped after 100 ms so the queued
// release can still go out. A late completion cannot retire a newer notify.
// Press and release return Retry when the stack did not take the report.
// Skip means the byte has no key or the six slots are full.

bool hid_ble_begin();
bool hid_ble_ready();
bool hid_ble_can_send();
bool hid_ble_take_drop();
HidSend hid_ble_press(uint8_t code);
HidSend hid_ble_press_raw(uint8_t code);
HidSend hid_ble_release_all();
