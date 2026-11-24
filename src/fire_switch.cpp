#include "fire_switch.h"

#include <stdio.h>

#include "console_log.h"
#include "mode_switch_poll.h"
#include "pin_map.h"

void fire_switch_begin() {
  const bool closed = mode_switch_view(ModeSwitch::Fire).stable;
  char line[80];
  snprintf(line, sizeof(line), "Fire switch GPIO%d, open is release, closed to GND is first",
           pin_gpio(PinFn::FireTiming));
  console_println(line);
  console_println(closed ? "fire first" : "fire release");
}

ChordFireMode fire_switch_mode() {
  return fire_mode_from_closed(mode_switch_view(ModeSwitch::Fire).stable);
}

bool fire_switch_poll(uint32_t now_ms) {
  (void)now_ms;
  return mode_switch_view(ModeSwitch::Fire).edge;
}
