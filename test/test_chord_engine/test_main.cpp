#include "chord_core.h"

#include <unity.h>

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

extern "C" void test_release_mode_waits_ten_ms(void) {
  ChordEngine engine;
  chord_engine_reset(&engine);

  ChordStep step = chord_engine_step(&engine, 0, 0, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));

  step = chord_engine_step(&engine, 0x0001, 1000, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(0x0001, engine.peak.mask);

  const uint32_t up = 1500;
  step = chord_engine_step(&engine, 0, up, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(0x0001, engine.peak.mask);

  step = chord_engine_step(&engine, 0, up + kChordReleaseGuardMs - 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));

  step = chord_engine_step(&engine, 0, up + kChordReleaseGuardMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0001, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT8(0, engine.peak.count);

  chord_engine_reset(&engine);
  chord_engine_step(&engine, 0x0001, 0, chord_timing_current());
  chord_engine_step(&engine, 0, 100, chord_timing_current());
  step = chord_engine_step(&engine, 0x0005, 105, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(0x0005, engine.peak.mask);

  engine.phase = ChordPhase::ReleaseGuard;
  engine.guard_since = 0;
  chord_peak_clear(&engine.peak);
  step = chord_engine_step(&engine, 0, 10, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));
}

extern "C" void test_first_up_fires_then_drains(void) {
  ChordEngine engine;
  chord_engine_reset(&engine);
  engine.mode = ChordFireMode::FirstUp;

  ChordStep step = chord_engine_step(&engine, 0x0001, 0, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&engine, 0x0003, 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0003, engine.peak.mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));

  step = chord_engine_step(&engine, 0x0002, 2, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0003, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Draining), static_cast<int>(engine.phase));

  step = chord_engine_step(&engine, 0x0007, 3, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Draining), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT8(0, engine.peak.count);

  step = chord_engine_step(&engine, 0, 4, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(engine.phase));

  // The key that just fired, back inside the window, is not a new chord.
  step = chord_engine_step(&engine, 0x0001, 5, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT8(0, engine.peak.count);

  const uint32_t empty = 6;
  step = chord_engine_step(&engine, 0, empty, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(engine.phase));
  step = chord_engine_step(&engine, 0, empty + kChordBounceMs, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));

  step = chord_engine_step(&engine, 0x0001, empty + kChordBounceMs + 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  step = chord_engine_step(&engine, 0, empty + kChordBounceMs + 2, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0001, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(engine.phase));
}

extern "C" void test_switch_to_first_during_guard_sends(void) {
  ChordEngine engine;
  chord_engine_reset(&engine);
  chord_engine_step(&engine, 0x0005, 0, chord_timing_current());
  chord_engine_step(&engine, 0, 20, chord_timing_current());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));

  ChordStep step = chord_engine_set_mode(&engine, ChordFireMode::ReleaseAll, 20);
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));

  step = chord_engine_set_mode(&engine, ChordFireMode::FirstUp, 20);
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0005, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordFireMode::FirstUp), static_cast<int>(engine.mode));

  step = chord_engine_step(&engine, 0, 30, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));

  chord_engine_reset(&engine);
  chord_engine_step(&engine, 0x0001, 0, chord_timing_current());
  step = chord_engine_set_mode(&engine, ChordFireMode::FirstUp, 0);
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
}

extern "C" void test_both_modes_send_a_chord_once(void) {
  const uint16_t chord = 0x0003;

  ChordEngine release;
  chord_engine_reset(&release);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordFireMode::ReleaseAll),
                        static_cast<int>(release.mode));

  ChordStep step = chord_engine_step(&release, chord, 0, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&release, chord, 8, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(chord, release.peak.mask);

  step = chord_engine_step(&release, 0, 20, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&release, 0, 20 + kChordReleaseGuardMs - 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&release, 0, 20 + kChordReleaseGuardMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(chord, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(release.phase));
  step = chord_engine_step(&release, 0, 40, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);

  step = chord_engine_step(&release, chord, 50, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&release, 0, 60, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&release, 0, 60 + kChordReleaseGuardMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(chord, step.fire_mask);
  step = chord_engine_step(&release, 0, 80, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);

  ChordEngine first;
  chord_engine_reset(&first);
  first.mode = ChordFireMode::FirstUp;

  step = chord_engine_step(&first, chord, 0, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&first, chord, 8, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&first, 0x0001, 9, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(chord, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Draining), static_cast<int>(first.phase));
  step = chord_engine_step(&first, 0x0001, 10, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&first, 0, 11, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(first.phase));

  step = chord_engine_step(&first, 0x0004, 20, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&first, 0, 21, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0004, step.fire_mask);
  step = chord_engine_step(&first, 0, 22, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
}

extern "C" void test_bounce_within_debounce_does_not_split(void) {
  TEST_ASSERT_TRUE(kChordBounceMs > kChordDebounceMs);
  TEST_ASSERT_TRUE(kChordReleaseGuardMs >= kChordBounceMs);
  TEST_ASSERT_TRUE(kChordReleaseGuardMs > kChordDebounceMs);

  ChordEngine engine;
  chord_engine_reset(&engine);
  const uint16_t chord = 0x0003;

  ChordStep step = chord_engine_step(&engine, chord, 0, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);

  const uint32_t up = 1000;
  step = chord_engine_step(&engine, 0, up, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));

  step = chord_engine_step(&engine, chord, up + kChordDebounceMs, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(chord, engine.peak.mask);

  const uint32_t up2 = up + kChordDebounceMs + 100;
  step = chord_engine_step(&engine, 0, up2, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&engine, 0, up2 + kChordReleaseGuardMs - 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&engine, 0, up2 + kChordReleaseGuardMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(chord, step.fire_mask);
  step = chord_engine_step(&engine, 0, up2 + kChordReleaseGuardMs + 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));
}

extern "C" void test_repress_inside_guard_merges(void) {
  ChordEngine engine;
  chord_engine_reset(&engine);

  ChordStep step = chord_engine_step(&engine, 0x0003, 0, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  const uint32_t up = 100;
  step = chord_engine_step(&engine, 0, up, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(0x0003, engine.peak.mask);

  step = chord_engine_step(&engine, 0x0007, up + kChordReleaseGuardMs - 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(0x0007, engine.peak.mask);

  const uint32_t up2 = up + 50;
  step = chord_engine_step(&engine, 0, up2, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&engine, 0, up2 + kChordReleaseGuardMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0007, step.fire_mask);
  step = chord_engine_step(&engine, 0, up2 + kChordReleaseGuardMs + 5, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
}

// あ (RT0) is a subset of か (LU + optional RT0). After the bounce window that
// nesting is the next chord, in either order. One millisecond earlier stays
// one peak, which is the contact-return case.
extern "C" void test_nested_chord_after_bounce_window_sends_both(void) {
  const uint16_t a = 0x0800;
  const uint16_t ka = 0x0802;
  const uint32_t up = 100;

  ChordEngine engine;
  chord_engine_reset(&engine);
  chord_engine_step(&engine, ka, 0, chord_timing_current());
  chord_engine_step(&engine, 0, up, chord_timing_current());
  ChordStep step = chord_engine_step(&engine, a, up + kChordBounceMs - 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(ka, engine.peak.mask);

  chord_engine_reset(&engine);
  chord_engine_step(&engine, ka, 0, chord_timing_current());
  chord_engine_step(&engine, 0, up, chord_timing_current());
  step = chord_engine_step(&engine, a, up + kChordBounceMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(ka, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(a, engine.peak.mask);

  const uint32_t up_a = up + kChordBounceMs + 40;
  step = chord_engine_step(&engine, 0, up_a, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&engine, 0, up_a + kChordReleaseGuardMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(a, step.fire_mask);

  chord_engine_reset(&engine);
  chord_engine_step(&engine, a, 0, chord_timing_current());
  chord_engine_step(&engine, 0, up, chord_timing_current());
  step = chord_engine_step(&engine, ka, up + kChordBounceMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(a, step.fire_mask);
  TEST_ASSERT_EQUAL_UINT16(ka, engine.peak.mask);

  chord_engine_reset(&engine);
  chord_engine_step(&engine, ka, 0, chord_timing_current());
  chord_engine_step(&engine, 0, up, chord_timing_current());
  step = chord_engine_step(&engine, a, up + 40, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(ka, step.fire_mask);
  TEST_ASSERT_EQUAL_UINT16(a, engine.peak.mask);
}

extern "C" void test_different_chord_inside_guard_sends_both(void) {
  ChordEngine engine;
  chord_engine_reset(&engine);

  const uint16_t ab = 0x0003;
  const uint16_t c = 0x0004;

  ChordStep step = chord_engine_step(&engine, ab, 0, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  const uint32_t up = 100;
  step = chord_engine_step(&engine, 0, up, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(ab, engine.peak.mask);
  TEST_ASSERT_EQUAL_UINT8(2, engine.peak.count);

  const uint32_t press_c = up + kChordReleaseGuardMs - 1;
  step = chord_engine_step(&engine, c, press_c, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(ab, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(c, engine.peak.mask);
  TEST_ASSERT_EQUAL_UINT8(1, engine.peak.count);

  const uint32_t up_c = press_c + 40;
  step = chord_engine_step(&engine, 0, up_c, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(c, engine.peak.mask);
  step = chord_engine_step(&engine, 0, up_c + kChordReleaseGuardMs - 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&engine, 0, up_c + kChordReleaseGuardMs, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(c, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));
  step = chord_engine_step(&engine, 0, up_c + kChordReleaseGuardMs + 1, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
}

extern "C" void test_first_up_draining_ignores_presses(void) {
  ChordEngine engine;
  chord_engine_reset(&engine);
  engine.mode = ChordFireMode::FirstUp;

  ChordStep step = chord_engine_step(&engine, 0x0003, 0, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  step = chord_engine_step(&engine, 0x0002, 1, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0003, step.fire_mask);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Draining), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT8(0, engine.peak.count);

  step = chord_engine_step(&engine, 0x0005, 2, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Draining), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(0, engine.peak.mask);

  step = chord_engine_step(&engine, 0x0004, 3, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Draining), static_cast<int>(engine.phase));

  step = chord_engine_step(&engine, 0, 4, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(engine.phase));

  step = chord_engine_step(&engine, 0x0004, 5, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0004, engine.peak.mask);
  step = chord_engine_step(&engine, 0, 6, chord_timing_current());
  TEST_ASSERT_TRUE(step.fire);
  TEST_ASSERT_EQUAL_UINT16(0x0004, step.fire_mask);
  step = chord_engine_step(&engine, 0, 7, chord_timing_current());
  TEST_ASSERT_FALSE(step.fire);
}

struct RepeatLog {
  int taps;
  int release_fires;
  uint16_t last_tap;
  uint16_t last_release;
};

static void repeat_poll(ChordEngine *engine, ChordRepeat *rep, RepeatLog *log, uint16_t keys,
                        uint32_t now, bool (*repeats_at)(uint16_t peak)) {
  const ChordStep step = chord_engine_step(engine, keys, now, chord_timing_current());
  const bool holding = engine->phase == ChordPhase::Holding;
  const uint16_t peak = holding ? engine->peak.mask : 0;
  const bool repeats = holding && peak != 0 && repeats_at != nullptr && repeats_at(peak);
  const ChordRepeatStep got = chord_repeat_step(rep, engine->phase, peak, repeats, step.fire,
                                                step.fire_mask, now, chord_timing_current());
  TEST_ASSERT_FALSE(got.send && step.fire);
  if (got.send) {
    log->taps++;
    log->last_tap = got.mask;
  }
  if (step.fire && !got.swallow_fire) {
    log->release_fires++;
    log->last_release = step.fire_mask;
  }
}

static bool repeats_bit0(uint16_t peak) { return peak == 0x0001; }

static bool repeats_none(uint16_t peak) {
  (void)peak;
  return false;
}

static bool repeats_bit0_or_bit01(uint16_t peak) { return peak == 0x0001 || peak == 0x0003; }

static void repeat_begin(ChordEngine *engine, ChordRepeat *rep, RepeatLog *log) {
  chord_engine_reset(engine);
  chord_repeat_reset(rep);
  log->taps = 0;
  log->release_fires = 0;
  log->last_tap = 0;
  log->last_release = 0;
}

extern "C" void test_repeat_settle_then_interval(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  const uint32_t settle = kChordRepeatSettleMs;
  const uint32_t delay = kChordRepeatDelayMs;
  const uint32_t next = delay + kChordRepeatIntervalMs;
  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, settle - 1, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(0, log.taps);
  repeat_poll(&engine, &rep, &log, 0x0001, settle, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
  TEST_ASSERT_EQUAL_UINT16(0x0001, log.last_tap);
  repeat_poll(&engine, &rep, &log, 0x0001, settle + 1, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, delay - 1, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
  repeat_poll(&engine, &rep, &log, 0x0001, delay, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(2, log.taps);
  repeat_poll(&engine, &rep, &log, 0x0001, next - 1, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(2, log.taps);
  repeat_poll(&engine, &rep, &log, 0x0001, next, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(3, log.taps);
  TEST_ASSERT_EQUAL_INT(0, log.release_fires);
}

extern "C" void test_repeat_short_tap_uses_release_fire(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 20, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(0, log.taps);
  TEST_ASSERT_EQUAL_INT(0, log.release_fires);
  repeat_poll(&engine, &rep, &log, 0, 30, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(0, log.taps);
  TEST_ASSERT_EQUAL_INT(1, log.release_fires);
  TEST_ASSERT_EQUAL_UINT16(0x0001, log.last_release);
}

extern "C" void test_repeat_release_after_first_tap_is_swallowed(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 50, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 60, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 70, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
  TEST_ASSERT_EQUAL_INT(0, log.release_fires);
}

extern "C" void test_repeat_guard_does_not_tick_while_up(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 50, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 400, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(2, log.taps);
  repeat_poll(&engine, &rep, &log, 0, 430, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 433, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(2, log.taps);
  repeat_poll(&engine, &rep, &log, 0, 440, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(2, log.taps);
  TEST_ASSERT_EQUAL_INT(0, log.release_fires);
}

extern "C" void test_repeat_bounce_in_guard_does_not_retap(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 50, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 55, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 60, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 100, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
  repeat_poll(&engine, &rep, &log, 0x0001, 400, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(2, log.taps);
  TEST_ASSERT_EQUAL_UINT16(0x0001, log.last_tap);
}

extern "C" void test_repeat_larger_peak_restarts_clock(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0003, 40, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0003, 90, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0003, 440, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(0, log.taps);
  repeat_poll(&engine, &rep, &log, 0, 500, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 510, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(0, log.taps);
  TEST_ASSERT_EQUAL_INT(1, log.release_fires);
  TEST_ASSERT_EQUAL_UINT16(0x0003, log.last_release);
}

extern "C" void test_repeat_larger_repeatable_peak_waits_again(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0_or_bit01);
  repeat_poll(&engine, &rep, &log, 0x0001, 50, repeats_bit0_or_bit01);
  TEST_ASSERT_EQUAL_UINT16(0x0001, log.last_tap);
  repeat_poll(&engine, &rep, &log, 0x0003, 60, repeats_bit0_or_bit01);
  repeat_poll(&engine, &rep, &log, 0x0003, 100, repeats_bit0_or_bit01);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
  repeat_poll(&engine, &rep, &log, 0x0003, 110, repeats_bit0_or_bit01);
  TEST_ASSERT_EQUAL_INT(2, log.taps);
  TEST_ASSERT_EQUAL_UINT16(0x0003, log.last_tap);
}

extern "C" void test_repeat_letter_hold_does_not_repeat(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_none);
  repeat_poll(&engine, &rep, &log, 0x0001, 1000, repeats_none);
  TEST_ASSERT_EQUAL_INT(0, log.taps);
  repeat_poll(&engine, &rep, &log, 0, 1010, repeats_none);
  repeat_poll(&engine, &rep, &log, 0, 1020, repeats_none);
  TEST_ASSERT_EQUAL_INT(0, log.taps);
  TEST_ASSERT_EQUAL_INT(1, log.release_fires);
  TEST_ASSERT_EQUAL_UINT16(0x0001, log.last_release);
}

extern "C" void test_repeat_late_poll_does_not_catch_up(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 500, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
  repeat_poll(&engine, &rep, &log, 0x0001, 510, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
  repeat_poll(&engine, &rep, &log, 0x0001, 533, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(2, log.taps);
}

extern "C" void test_repeat_first_up_swallows_after_tap(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);
  engine.mode = ChordFireMode::FirstUp;

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 20, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(0, log.taps);
  TEST_ASSERT_EQUAL_INT(1, log.release_fires);

  repeat_begin(&engine, &rep, &log);
  engine.mode = ChordFireMode::FirstUp;
  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 50, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 80, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
  TEST_ASSERT_EQUAL_INT(0, log.release_fires);
}

static void assert_no_send(const ChordDispatch &sent) {
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT16(0, sent.mask0);
  TEST_ASSERT_EQUAL_UINT16(0, sent.mask1);
  TEST_ASSERT_EQUAL_UINT32(0, sent.wake_ms);
}

extern "C" void test_dispatch_release_wakes_then_sends_once(void) {
  ChordEngine engine;
  ChordRepeat rep;
  chord_engine_reset(&engine);
  chord_repeat_reset(&rep);

  ChordDispatch sent = chord_dispatch_step(&engine, &rep, 0x0001, 1000, repeats_none,
                                           chord_timing_current());
  assert_no_send(sent);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));

  const uint32_t up = 1500;
  sent = chord_dispatch_step(&engine, &rep, 0, up, repeats_none, chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT32(up + kChordReleaseGuardMs, sent.wake_ms);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));

  sent = chord_dispatch_step(&engine, &rep, 0, up + kChordReleaseGuardMs - 1, repeats_none,
                             chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT32(up + kChordReleaseGuardMs, sent.wake_ms);

  sent = chord_dispatch_step(&engine, &rep, 0, up + kChordReleaseGuardMs, repeats_none,
                             chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(1, sent.count);
  TEST_ASSERT_EQUAL_UINT16(0x0001, sent.mask0);
  TEST_ASSERT_EQUAL_UINT16(0, sent.mask1);
  TEST_ASSERT_EQUAL_UINT32(0, sent.wake_ms);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));
}

extern "C" void test_dispatch_repeat_wake_follows_settle_delay_interval(void) {
  ChordEngine engine;
  ChordRepeat rep;
  chord_engine_reset(&engine);
  chord_repeat_reset(&rep);

  ChordDispatch sent = chord_dispatch_step(&engine, &rep, 0x0001, 0, repeats_bit0,
                                           chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT32(kChordRepeatSettleMs, sent.wake_ms);

  sent = chord_dispatch_step(&engine, &rep, 0x0001, kChordRepeatSettleMs - 1, repeats_bit0,
                             chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT32(kChordRepeatSettleMs, sent.wake_ms);

  sent = chord_dispatch_step(&engine, &rep, 0x0001, kChordRepeatSettleMs, repeats_bit0,
                             chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(1, sent.count);
  TEST_ASSERT_EQUAL_UINT16(0x0001, sent.mask0);
  TEST_ASSERT_EQUAL_UINT16(0, sent.mask1);
  TEST_ASSERT_EQUAL_UINT32(kChordRepeatDelayMs, sent.wake_ms);
  TEST_ASSERT_NOT_EQUAL(kChordRepeatSettleMs, sent.wake_ms);

  sent = chord_dispatch_step(&engine, &rep, 0x0001, kChordRepeatDelayMs, repeats_bit0,
                             chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(1, sent.count);
  TEST_ASSERT_EQUAL_UINT16(0x0001, sent.mask0);
  const uint32_t after_delay = kChordRepeatDelayMs + kChordRepeatIntervalMs;
  TEST_ASSERT_EQUAL_UINT32(after_delay, sent.wake_ms);

  sent = chord_dispatch_step(&engine, &rep, 0x0001, after_delay, repeats_bit0,
                             chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(1, sent.count);
  TEST_ASSERT_EQUAL_UINT32(after_delay + kChordRepeatIntervalMs, sent.wake_ms);
}

extern "C" void test_dispatch_release_after_repeat_is_swallowed(void) {
  ChordEngine engine;
  ChordRepeat rep;
  chord_engine_reset(&engine);
  chord_repeat_reset(&rep);

  chord_dispatch_step(&engine, &rep, 0x0001, 0, repeats_bit0, chord_timing_current());
  ChordDispatch sent = chord_dispatch_step(&engine, &rep, 0x0001, 50, repeats_bit0,
                                           chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(1, sent.count);

  const uint32_t up = 60;
  sent = chord_dispatch_step(&engine, &rep, 0, up, repeats_bit0, chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT32(up + kChordReleaseGuardMs, sent.wake_ms);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));

  sent = chord_dispatch_step(&engine, &rep, 0, up + kChordReleaseGuardMs, repeats_bit0,
                             chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT16(0, sent.mask0);
  TEST_ASSERT_EQUAL_UINT32(0, sent.wake_ms);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Idle), static_cast<int>(engine.phase));
}

extern "C" void test_dispatch_hold_without_repeat_wakes_only_on_release(void) {
  ChordEngine engine;
  ChordRepeat rep;
  chord_engine_reset(&engine);
  chord_repeat_reset(&rep);

  ChordDispatch sent = chord_dispatch_step(&engine, &rep, 0x0001, 0, repeats_none,
                                           chord_timing_current());
  assert_no_send(sent);
  sent = chord_dispatch_step(&engine, &rep, 0x0001, 1000, repeats_none, chord_timing_current());
  assert_no_send(sent);

  const uint32_t up = 1010;
  sent = chord_dispatch_step(&engine, &rep, 0, up, repeats_none, chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT32(up + kChordReleaseGuardMs, sent.wake_ms);

  sent = chord_dispatch_step(&engine, &rep, 0, up + kChordReleaseGuardMs, repeats_none,
                             chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(1, sent.count);
  TEST_ASSERT_EQUAL_UINT16(0x0001, sent.mask0);
  TEST_ASSERT_EQUAL_UINT32(0, sent.wake_ms);
}

extern "C" void test_dispatch_set_mode_swallows_only_after_a_tap(void) {
  ChordEngine engine;
  ChordRepeat rep;
  chord_engine_reset(&engine);
  chord_repeat_reset(&rep);

  chord_dispatch_step(&engine, &rep, 0x0001, 0, repeats_bit0, chord_timing_current());
  chord_dispatch_step(&engine, &rep, 0, 20, repeats_bit0, chord_timing_current());
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));
  ChordDispatch sent = chord_dispatch_set_mode(&engine, &rep, ChordFireMode::FirstUp, 25,
                                               repeats_bit0, chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(1, sent.count);
  TEST_ASSERT_EQUAL_UINT16(0x0001, sent.mask0);
  TEST_ASSERT_EQUAL_UINT32(25 + kChordBounceMs, sent.wake_ms);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(engine.phase));

  chord_engine_reset(&engine);
  chord_repeat_reset(&rep);
  chord_dispatch_step(&engine, &rep, 0x0001, 0, repeats_bit0, chord_timing_current());
  chord_dispatch_step(&engine, &rep, 0x0001, 50, repeats_bit0, chord_timing_current());
  chord_dispatch_step(&engine, &rep, 0, 60, repeats_bit0, chord_timing_current());
  sent = chord_dispatch_set_mode(&engine, &rep, ChordFireMode::FirstUp, 65, repeats_bit0,
                                 chord_timing_current());
  TEST_ASSERT_EQUAL_UINT8(0, sent.count);
  TEST_ASSERT_EQUAL_UINT16(0, sent.mask0);
  TEST_ASSERT_EQUAL_UINT32(65 + kChordBounceMs, sent.wake_ms);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Suppress), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordFireMode::FirstUp), static_cast<int>(engine.mode));
}

extern "C" void test_dispatch_null_state_is_untouched(void) {
  ChordEngine engine;
  ChordRepeat rep;
  chord_engine_reset(&engine);
  chord_repeat_reset(&rep);
  engine.phase = ChordPhase::Holding;
  engine.peak.mask = 0x0001;
  engine.peak.count = 1;
  engine.mode = ChordFireMode::ReleaseAll;

  assert_no_send(
      chord_dispatch_step(nullptr, &rep, 0x0001, 10, repeats_bit0, chord_timing_current()));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordRepeatPhase::Idle), static_cast<int>(rep.phase));

  assert_no_send(
      chord_dispatch_step(&engine, nullptr, 0x0001, 10, repeats_bit0, chord_timing_current()));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
  TEST_ASSERT_EQUAL_UINT16(0x0001, engine.peak.mask);

  assert_no_send(chord_dispatch_set_mode(nullptr, &rep, ChordFireMode::FirstUp, 10, repeats_bit0,
                                         chord_timing_current()));
  assert_no_send(chord_dispatch_set_mode(&engine, nullptr, ChordFireMode::FirstUp, 10, repeats_bit0,
                                         chord_timing_current()));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordFireMode::ReleaseAll), static_cast<int>(engine.mode));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::Holding), static_cast<int>(engine.phase));
}

extern "C" void test_repeat_switch_to_first_swallows_guard_fire(void) {
  ChordEngine engine;
  ChordRepeat rep;
  RepeatLog log;
  repeat_begin(&engine, &rep, &log);

  repeat_poll(&engine, &rep, &log, 0x0001, 0, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0x0001, 50, repeats_bit0);
  repeat_poll(&engine, &rep, &log, 0, 60, repeats_bit0);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordPhase::ReleaseGuard), static_cast<int>(engine.phase));

  const ChordStep step = chord_engine_set_mode(&engine, ChordFireMode::FirstUp, 65);
  TEST_ASSERT_TRUE(step.fire);
  const ChordRepeatStep got = chord_repeat_step(&rep, engine.phase, 0, false, step.fire,
                                                step.fire_mask, 65, chord_timing_current());
  TEST_ASSERT_FALSE(got.send);
  TEST_ASSERT_TRUE(got.swallow_fire);
  TEST_ASSERT_EQUAL_INT(1, log.taps);
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_release_mode_waits_ten_ms);
  RUN_TEST(test_first_up_fires_then_drains);
  RUN_TEST(test_switch_to_first_during_guard_sends);
  RUN_TEST(test_both_modes_send_a_chord_once);
  RUN_TEST(test_bounce_within_debounce_does_not_split);
  RUN_TEST(test_repress_inside_guard_merges);
  RUN_TEST(test_nested_chord_after_bounce_window_sends_both);
  RUN_TEST(test_different_chord_inside_guard_sends_both);
  RUN_TEST(test_first_up_draining_ignores_presses);
  RUN_TEST(test_repeat_settle_then_interval);
  RUN_TEST(test_repeat_short_tap_uses_release_fire);
  RUN_TEST(test_repeat_release_after_first_tap_is_swallowed);
  RUN_TEST(test_repeat_guard_does_not_tick_while_up);
  RUN_TEST(test_repeat_bounce_in_guard_does_not_retap);
  RUN_TEST(test_repeat_larger_peak_restarts_clock);
  RUN_TEST(test_repeat_larger_repeatable_peak_waits_again);
  RUN_TEST(test_repeat_letter_hold_does_not_repeat);
  RUN_TEST(test_repeat_late_poll_does_not_catch_up);
  RUN_TEST(test_repeat_first_up_swallows_after_tap);
  RUN_TEST(test_repeat_switch_to_first_swallows_guard_fire);
  RUN_TEST(test_dispatch_release_wakes_then_sends_once);
  RUN_TEST(test_dispatch_repeat_wake_follows_settle_delay_interval);
  RUN_TEST(test_dispatch_release_after_repeat_is_swallowed);
  RUN_TEST(test_dispatch_hold_without_repeat_wakes_only_on_release);
  RUN_TEST(test_dispatch_set_mode_swallows_only_after_a_tap);
  RUN_TEST(test_dispatch_null_state_is_untouched);
  return UNITY_END();
}
