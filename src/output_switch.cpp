#include "output_switch.h"

#include <stdio.h>

#include <driver/gpio.h>
#include <esp_rom_sys.h>

#include <Arduino.h>

#include "console_log.h"
#include "mode_switch_poll.h"
#include "pin_map.h"
#include "settings.h"

static bool g_boot_closed = false;
// False until the debounced level has matched the latch for one interval.
static bool g_latch_confirmed = false;

bool output_switch_boot_closed() {
  static bool sampled = false;
  static bool closed = false;
  if (sampled) return closed;
  const int pin = pin_gpio(PinFn::OutputMode);
  gpio_config_t cfg = {};
  cfg.pin_bit_mask = 1ULL << pin;
  cfg.mode = GPIO_MODE_INPUT;
  cfg.pull_up_en = GPIO_PULLUP_ENABLE;
  cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
  cfg.intr_type = GPIO_INTR_DISABLE;
  if (gpio_config(&cfg) == ESP_OK) {
    esp_rom_delay_us(kSwitchDebounceMs * 1000);
    closed = gpio_get_level(static_cast<gpio_num_t>(pin)) == 0;
  }
  sampled = true;
  return closed;
}

void output_switch_begin() {
  g_boot_closed = output_switch_boot_closed();
  g_latch_confirmed = false;
  char line[72];
  snprintf(line, sizeof(line), "Output switch GPIO%d, open is USB, closed to GND is BLE",
           pin_gpio(PinFn::OutputMode));
  console_println(line);
  console_println(g_boot_closed ? "output BLE" : "output USB");
}

OutputMode output_switch_mode() { return output_mode_from_closed(g_boot_closed); }

bool output_switch_closed() { return mode_switch_view(ModeSwitch::Output).stable; }

void output_switch_poll(uint32_t now_ms) {
  const ModeSwitchView view = mode_switch_view(ModeSwitch::Output);
  if (!g_latch_confirmed && view.stable == g_boot_closed && view.raw == g_boot_closed &&
      (now_ms - view.change_ms) >= kSwitchDebounceMs) {
    g_latch_confirmed = true;
  }
}

bool output_switch_restart_requested() {
  const bool stable = mode_switch_view(ModeSwitch::Output).stable;
  // The latch and the first agreeing debounce are one decision.
  if (!g_latch_confirmed && stable == g_boot_closed) return false;
  return output_switch_requests_restart(g_boot_closed, stable);
}
