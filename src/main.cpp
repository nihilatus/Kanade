#include <Arduino.h>

#include <stdio.h>

#include <esp_system.h>

#include "buttons.h"
#include "chord_timing.h"
#include "chord_timing_store.h"
#include "chords.h"
#include "config_server.h"
#include "console_commands.h"
#include "console_log.h"
#include "fire_switch.h"
#include "hid_keyboard.h"
#include "mode_switch_poll.h"
#include "output_policy.h"
#include "output_switch.h"

// Set to 0 (or -DCHORD_MEASURE_LOOP=0) to leave loop timing out of the scan.
#ifndef CHORD_MEASURE_LOOP
#define CHORD_MEASURE_LOOP 1
#endif

// Kanade on ESP32-S3-DevKitC-1 N16R8 — chord keyboard.
// GPIO16 open: USB HID on the port labeled USB (OTG). Closed to GND: BLE HID.
// Plug the UART header in for the log. Chord switches: GPIO to one side, GND to the other.

void setup() {
  console_ensure();
  chord_timing_store_load();
#if ARDUINO_USB_CDC_ON_BOOT
  delay(200);
#endif
  console_println("");
  console_println("Kanade");
  char line[192];
  snprintf(line, sizeof(line), "14 direct keys, active-low, %u ms debounce",
           static_cast<unsigned>(chord_timing_current().debounce_ms));
  console_println(line);
  size_t used = 0;
  int wrote = snprintf(line, sizeof(line), "pins");
  if (wrote > 0) used = static_cast<size_t>(wrote);
  for (uint8_t i = 0; i < BTN_COUNT && used < sizeof(line); ++i) {
    wrote = snprintf(line + used, sizeof(line) - used, " %s=GPIO%d", kButtons[i].name,
                     kButtons[i].pin);
    if (wrote < 0 || static_cast<size_t>(wrote) >= sizeof(line) - used) break;
    used += static_cast<size_t>(wrote);
  }
  console_println(line);

  buttons_begin();
  mode_switch_poll_begin();
  output_switch_begin();
  fire_switch_begin();
  chords_begin();
  config_server_begin();
  const OutputMode mode = output_switch_mode();
  if (output_starts_usb(mode)) {
    if (!hid_keyboard_begin(OutputMode::Usb)) console_println("USB keyboard failed");
  } else if (output_starts_ble(mode, config_server_wifi_closed())) {
    if (!hid_keyboard_begin(OutputMode::Ble)) console_println("BLE keyboard failed");
  } else {
    console_println("BLE held, AP only");
  }
}

static void restart_for_switch() {
  const bool output = output_switch_restart_requested();
  const bool wifi = config_server_restart_requested();
  if (!output && !wifi) return;
  hid_keyboard_silence();
  hid_keyboard_poll();
  console_println(output ? "output switch restart" : "wifi switch restart");
  delay(50);
  if (hid_keyboard_release_pending()) hid_keyboard_poll();
  esp_restart();
}

#if CHORD_MEASURE_LOOP
// First 2000 loop() bodies in each WiFi mode. delay(1) is included.
static constexpr uint32_t kLoopMeasureSamples = 2000;

struct LoopMeasure {
  uint32_t max_off_us = 0;
  uint32_t max_on_us = 0;
  uint32_t n_off = 0;
  uint32_t n_on = 0;
  bool done_off = false;
  bool done_on = false;
};

static LoopMeasure g_loop_measure;

static bool loop_measure_done() { return g_loop_measure.done_off && g_loop_measure.done_on; }

static void loop_measure_note(uint32_t elapsed_us, bool ap_on) {
  uint32_t *max_us = ap_on ? &g_loop_measure.max_on_us : &g_loop_measure.max_off_us;
  uint32_t *count = ap_on ? &g_loop_measure.n_on : &g_loop_measure.n_off;
  bool *done = ap_on ? &g_loop_measure.done_on : &g_loop_measure.done_off;
  if (*done) return;
  if (elapsed_us > *max_us) *max_us = elapsed_us;
  if (++(*count) < kLoopMeasureSamples) return;
  *done = true;
  char line[48];
  snprintf(line, sizeof(line), "loop max AP %s %u us", ap_on ? "on" : "off",
           static_cast<unsigned>(*max_us));
  console_println(line);
}
#endif

struct InputGate {
  // False until loop() sees the AP. setup() may already have started it.
  bool ap_was_up = false;
  // False until every chord key has been debounced up after boot or AP-off,
  // or until a stuck contact has been latched as a baseline.
  // Held keys must not enter the chord engine as a fresh chord.
  bool input_armed = false;
  bool unarmed_wait = false;
  uint32_t unarmed_since = 0;
  // Bits held when the wait gave up. Cleared one by one as each key is seen up.
  // Those bits are not part of the mask the engine sees.
  uint16_t baseline = 0;
};

static InputGate g_gate;

static uint16_t chord_mask() {
  const uint16_t raw = buttons_mask();
  g_gate.baseline = static_cast<uint16_t>(g_gate.baseline & raw);
  return static_cast<uint16_t>(raw & static_cast<uint16_t>(~g_gate.baseline));
}

static void disarm_input() {
  g_gate.input_armed = false;
  g_gate.unarmed_wait = false;
  g_gate.baseline = 0;
}

static void arm_input(uint16_t baseline) {
  g_gate.baseline = baseline;
  buttons_resync();
  g_gate.input_armed = true;
  g_gate.unarmed_wait = false;
}

void loop() {
#if CHORD_MEASURE_LOOP
  const bool timing = !loop_measure_done();
  const uint32_t loop_t0 = timing ? micros() : 0;
#endif
  const uint32_t now_ms = millis();
  mode_switch_poll(now_ms);
  output_switch_poll(now_ms);
  config_server_poll(output_switch_mode());
  restart_for_switch();
  const bool ap_up = config_ap_is_up();
  if (ap_up != g_gate.ap_was_up) {
    if (ap_up) {
      chords_abandon();
      hid_keyboard_silence();
      disarm_input();
    } else {
      buttons_resync();
    }
    g_gate.ap_was_up = ap_up;
  }
  if (fire_switch_poll(millis())) chords_apply_fire_switch();
  if (!ap_up) {
    buttons_poll();
    console_commands_trace_keys();
    if (!g_gate.input_armed) {
      if (!g_gate.unarmed_wait) {
        g_gate.unarmed_since = millis();
        g_gate.unarmed_wait = true;
      }
      if (buttons_mask() == 0) {
        arm_input(0);
      } else if (static_cast<uint32_t>(millis() - g_gate.unarmed_since) >= kInputArmTimeoutMs) {
        arm_input(buttons_mask());
        console_println("input armed, held keys are baseline");
      }
    }
    if (g_gate.input_armed) chords_poll(chord_mask());
  }
  // A release-all still has to leave the host, including while the AP is up
  // or chord input is waiting for every key to read up. Nothing else is sent.
  if ((!ap_up && g_gate.input_armed) || hid_keyboard_release_pending()) hid_keyboard_poll();
  console_commands_poll();
  delay(1);
#if CHORD_MEASURE_LOOP
  if (timing) loop_measure_note(micros() - loop_t0, config_ap_is_up());
#endif
}
