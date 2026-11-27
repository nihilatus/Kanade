#pragma once

#include <stdint.h>

#include "output_policy.h"

// GPIO16, INPUT_PULLUP, closed to GND. The boot level is the mode until restart.
// output_switch_boot_closed() latches that level once, before app_main, after
// the same kSwitchDebounceMs the poll uses. A failed pin config counts as open
// (USB). output_switch_begin() uses the latch and does not read again.
// mode_switch_poll debounces this pin. Until that result has agreed with the
// latch for one debounce, a matching level does not restart. A stable level that differs from boot
// still restarts. The mode is not written to NVS or LittleFS.

// Latched boot level. Closed to GND is true. Safe to call before setup().
bool output_switch_boot_closed();
void output_switch_begin();
OutputMode output_switch_mode();
// Debounced level. This can differ from output_switch_mode() in the loop
// that notices the change, before the caller restarts. Closed to GND is true.
bool output_switch_closed();
void output_switch_poll(uint32_t now_ms);
bool output_switch_restart_requested();
