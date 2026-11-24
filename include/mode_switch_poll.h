#pragma once

#include <stdint.h>

#include "mode_switches.h"

// The only digitalRead of the mode-switch pins. Wifi, output, and fire
// consume the debounced level and edges. Restart policy stays in output_policy.h.
// Output's boot level is the early latch from output_switch_boot_closed().
// A failed gpio_config on wifi or fire counts as open.

struct ModeSwitchView {
  bool raw;
  bool stable;
  bool boot;
  uint32_t change_ms;
  bool edge;
};

void mode_switch_poll_begin();
void mode_switch_poll(uint32_t now_ms);
ModeSwitchView mode_switch_view(ModeSwitch id);
