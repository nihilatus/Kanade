#include "mode_switch_poll.h"

#include <driver/gpio.h>
#include <esp_rom_sys.h>

#include <Arduino.h>

#include "output_switch.h"
#include "settings.h"

struct Slot {
  bool raw;
  bool stable;
  bool boot;
  uint32_t change_ms;
  bool edge;
};

static Slot g_slots[kModeSwitchCount];

static Slot &slot_of(ModeSwitch id) { return g_slots[static_cast<int>(id)]; }

static bool level_closed(int pin) {
  gpio_config_t cfg = {};
  cfg.pin_bit_mask = 1ULL << pin;
  cfg.mode = GPIO_MODE_INPUT;
  cfg.pull_up_en = GPIO_PULLUP_ENABLE;
  cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
  cfg.intr_type = GPIO_INTR_DISABLE;
  if (gpio_config(&cfg) != ESP_OK) return false;
  esp_rom_delay_us(100);
  return gpio_get_level(static_cast<gpio_num_t>(pin)) == 0;
}

void mode_switch_poll_begin() {
  for (int i = 0; i < kModeSwitchCount; ++i) {
    const ModeSwitchDesc &desc = kModeSwitches[i];
    const int pin = pin_gpio(desc.pin);
    const bool closed = desc.id == ModeSwitch::Output ? output_switch_boot_closed()
                                                      : level_closed(pin);
    pinMode(pin, INPUT_PULLUP);
    Slot &slot = g_slots[i];
    slot.raw = closed;
    slot.stable = closed;
    slot.boot = closed;
    slot.change_ms = millis();
    slot.edge = false;
  }
}

void mode_switch_poll(uint32_t now_ms) {
  for (int i = 0; i < kModeSwitchCount; ++i) {
    const int pin = pin_gpio(kModeSwitches[i].pin);
    const bool closed = digitalRead(pin) == LOW;
    Slot &slot = g_slots[i];
    slot.edge = false;
    if (closed != slot.raw) {
      slot.raw = closed;
      slot.change_ms = now_ms;
    }
    if ((now_ms - slot.change_ms) >= kSwitchDebounceMs && slot.stable != slot.raw) {
      slot.stable = slot.raw;
      slot.edge = true;
    }
  }
}

ModeSwitchView mode_switch_view(ModeSwitch id) {
  const Slot &slot = slot_of(id);
  return ModeSwitchView{slot.raw, slot.stable, slot.boot, slot.change_ms, slot.edge};
}
