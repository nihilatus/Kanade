#include "chord_core.h"

#include "chord_timing.h"

// ReleaseGuard has already seen every key up. A subset is keys from this
// chord bouncing. A superset is the same chord still landing. Either counts
// only inside the running bounce window; a later nested mask is the next chord.
static bool release_guard_same_chord(const ChordPeak &peak, uint16_t mask) {
  if (peak.count == 0) return true;
  const uint16_t shared = static_cast<uint16_t>(mask & peak.mask);
  return shared == mask || shared == peak.mask;
}

void chord_engine_reset(ChordEngine *engine) {
  if (engine == nullptr) return;
  engine->phase = ChordPhase::Idle;
  engine->mode = ChordFireMode::ReleaseAll;
  chord_peak_clear(&engine->peak);
  engine->guard_since = 0;
  engine->spent = 0;
  engine->suppress_empty = false;
}

static void begin_suppress(ChordEngine *engine, uint16_t sent, uint32_t now_ms) {
  engine->spent = sent;
  engine->phase = ChordPhase::Suppress;
  engine->guard_since = now_ms;
  engine->suppress_empty = true;
}

static bool suppress_same_chord(const ChordEngine *engine, uint16_t mask) {
  ChordPeak sent{};
  chord_note_snapshot(&sent, engine->spent);
  return release_guard_same_chord(sent, mask);
}

static ChordStep take_peak(ChordEngine *engine) {
  const uint16_t mask = engine->peak.mask;
  chord_peak_clear(&engine->peak);
  ChordStep step{};
  step.fire = mask != 0;
  step.fire_mask = mask;
  return step;
}

static void begin_hold(ChordEngine *engine, uint16_t mask) {
  engine->phase = ChordPhase::Holding;
  chord_peak_clear(&engine->peak);
  chord_note_snapshot(&engine->peak, mask);
}

ChordStep chord_engine_step(ChordEngine *engine, uint16_t mask, uint32_t now_ms,
                            const ChordTiming &timing) {
  ChordStep step{};
  if (engine == nullptr) return step;

  switch (engine->phase) {
    case ChordPhase::Idle:
      if (mask != 0) begin_hold(engine, mask);
      break;

    case ChordPhase::Holding:
      if (engine->mode == ChordFireMode::FirstUp) {
        if (chord_peak_broken(engine->peak, mask)) {
          step = take_peak(engine);
          if (mask == 0) begin_suppress(engine, step.fire_mask, now_ms);
          else {
            engine->spent = step.fire_mask;
            engine->phase = ChordPhase::Draining;
          }
        } else {
          chord_note_snapshot(&engine->peak, mask);
        }
      } else if (mask == 0) {
        engine->phase = ChordPhase::ReleaseGuard;
        engine->guard_since = now_ms;
      } else {
        chord_note_snapshot(&engine->peak, mask);
      }
      break;

    case ChordPhase::ReleaseGuard:
      if (mask != 0) {
        const uint32_t gap = now_ms - engine->guard_since;
        if (gap < chord_timing_bounce_from(timing) &&
            release_guard_same_chord(engine->peak, mask)) {
          engine->phase = ChordPhase::Holding;
          chord_note_snapshot(&engine->peak, mask);
        } else {
          step = take_peak(engine);
          begin_hold(engine, mask);
        }
      } else if ((now_ms - engine->guard_since) >= timing.release_guard_ms) {
        engine->phase = ChordPhase::Idle;
        step = take_peak(engine);
      }
      break;

    case ChordPhase::Draining:
      if (mask == 0) begin_suppress(engine, engine->spent, now_ms);
      break;

    case ChordPhase::Suppress:
      if (mask == 0) {
        if (!engine->suppress_empty) {
          engine->suppress_empty = true;
          engine->guard_since = now_ms;
        }
        if ((now_ms - engine->guard_since) >= chord_timing_bounce_from(timing)) {
          engine->phase = ChordPhase::Idle;
          engine->spent = 0;
          engine->suppress_empty = false;
        }
        break;
      }
      // The empty stretch already finished before this sample. This is the
      // next chord, including a return of the same keys after the window.
      if (engine->suppress_empty &&
          (now_ms - engine->guard_since) >= chord_timing_bounce_from(timing)) {
        begin_hold(engine, mask);
        break;
      }
      engine->suppress_empty = false;
      if (!suppress_same_chord(engine, mask)) begin_hold(engine, mask);
      break;
  }
  return step;
}

ChordStep chord_engine_set_mode(ChordEngine *engine, ChordFireMode mode, uint32_t now_ms) {
  ChordStep step{};
  if (engine == nullptr) return step;
  if (mode != engine->mode && mode == ChordFireMode::FirstUp &&
      engine->phase == ChordPhase::ReleaseGuard) {
    step = take_peak(engine);
    begin_suppress(engine, step.fire_mask, now_ms);
  }
  engine->mode = mode;
  return step;
}

void chord_repeat_reset(ChordRepeat *rep) {
  if (rep == nullptr) return;
  rep->phase = ChordRepeatPhase::Idle;
  rep->mask = 0;
  rep->since_ms = 0;
  rep->next_ms = 0;
}

static void arm_repeat(ChordRepeat *rep, uint16_t mask, uint32_t now_ms) {
  rep->phase = ChordRepeatPhase::Watching;
  rep->mask = mask;
  rep->since_ms = now_ms;
  rep->next_ms = 0;
}

static bool repeat_already_sent(ChordRepeatPhase phase) {
  return phase == ChordRepeatPhase::Sent || phase == ChordRepeatPhase::Repeating;
}

ChordRepeatStep chord_repeat_step(ChordRepeat *rep, ChordPhase phase, uint16_t peak_mask,
                                  bool peak_repeats, bool engine_fired, uint16_t fired_mask,
                                  uint32_t now_ms, const ChordTiming &timing) {
  ChordRepeatStep step;
  step.send = false;
  step.mask = 0;
  step.swallow_fire = false;
  if (rep == nullptr) return step;

  // The engine fire is the release copy. Drop it when this hold already tapped.
  if (engine_fired && repeat_already_sent(rep->phase) && fired_mask != 0 &&
      fired_mask == rep->mask) {
    step.swallow_fire = true;
  }
  if (engine_fired) {
    // A fire that also starts the next hold must not also emit a repeat tap.
    if (phase == ChordPhase::Holding && peak_mask != 0) arm_repeat(rep, peak_mask, now_ms);
    else chord_repeat_reset(rep);
    return step;
  }

  // ReleaseGuard and Draining keep the clock so a bounce can resume the same
  // peak without a second first tap. Keys are up or draining, so do not send.
  if (phase != ChordPhase::Holding || peak_mask == 0) return step;

  if (peak_mask != rep->mask) {
    arm_repeat(rep, peak_mask, now_ms);
    return step;
  }
  if (!peak_repeats) return step;

  const uint32_t held_ms = now_ms - rep->since_ms;
  const uint32_t delay_ms = timing.repeat_delay_ms;
  const uint32_t interval_ms = timing.repeat_interval_ms;
  if (rep->phase == ChordRepeatPhase::Watching) {
    if (held_ms < kChordRepeatSettleMs) return step;
    step.send = true;
    step.mask = peak_mask;
    // A stalled poll may cross both marks. Still one tap; the next waits an interval.
    if (held_ms >= delay_ms) {
      rep->phase = ChordRepeatPhase::Repeating;
      rep->next_ms = now_ms + interval_ms;
    } else {
      rep->phase = ChordRepeatPhase::Sent;
    }
    return step;
  }
  if (rep->phase == ChordRepeatPhase::Sent) {
    if (held_ms < delay_ms) return step;
    step.send = true;
    step.mask = peak_mask;
    rep->phase = ChordRepeatPhase::Repeating;
    rep->next_ms = now_ms + interval_ms;
    return step;
  }
  if (rep->phase == ChordRepeatPhase::Repeating) {
    // One tap per poll. A late poll does not emit the ones it skipped.
    if (static_cast<int32_t>(now_ms - rep->next_ms) < 0) return step;
    step.send = true;
    step.mask = peak_mask;
    rep->next_ms = now_ms + interval_ms;
  }
  return step;
}

// A time that is already due is 0 so the caller does not spin: the step that
// observes it performs the send.
static uint32_t future_at(uint32_t now_ms, uint32_t at) {
  if (static_cast<int32_t>(at - now_ms) <= 0) return 0;
  return at;
}

static uint32_t sooner(uint32_t now_ms, uint32_t wake, uint32_t at) {
  const uint32_t next = future_at(now_ms, at);
  if (next == 0) return wake;
  if (wake == 0 || static_cast<int32_t>(next - wake) < 0) return next;
  return wake;
}

static uint32_t dispatch_wake(const ChordEngine &engine, const ChordRepeat &rep, bool peak_repeats,
                              uint32_t now_ms, const ChordTiming &timing) {
  uint32_t wake = 0;
  if (engine.phase == ChordPhase::ReleaseGuard) {
    wake = sooner(now_ms, wake, engine.guard_since + timing.release_guard_ms);
  }
  if (engine.phase == ChordPhase::Suppress && engine.suppress_empty) {
    wake = sooner(now_ms, wake, engine.guard_since + chord_timing_bounce_from(timing));
  }
  if (engine.phase != ChordPhase::Holding || engine.peak.mask == 0) return wake;
  if (rep.mask != engine.peak.mask || !peak_repeats) return wake;
  if (rep.phase == ChordRepeatPhase::Watching) {
    wake = sooner(now_ms, wake, rep.since_ms + kChordRepeatSettleMs);
  } else if (rep.phase == ChordRepeatPhase::Sent) {
    wake = sooner(now_ms, wake, rep.since_ms + timing.repeat_delay_ms);
  } else if (rep.phase == ChordRepeatPhase::Repeating) {
    wake = sooner(now_ms, wake, rep.next_ms);
  }
  return wake;
}

static void push_mask(ChordDispatch *out, uint16_t mask) {
  if (mask == 0 || out->count >= 2) return;
  if (out->count == 0) out->mask0 = mask;
  else out->mask1 = mask;
  out->count = static_cast<uint8_t>(out->count + 1);
}

static ChordDispatch finish_dispatch(ChordEngine *engine, ChordRepeat *rep, const ChordStep &step,
                                     uint32_t now_ms, ChordPeakRepeats peak_repeats,
                                     const ChordTiming &timing) {
  ChordDispatch out{};
  const bool holding = engine->phase == ChordPhase::Holding;
  const uint16_t peak = holding ? engine->peak.mask : 0;
  const bool repeats = holding && peak != 0 && peak_repeats != nullptr && peak_repeats(peak);
  const ChordRepeatStep got = chord_repeat_step(rep, engine->phase, peak, repeats, step.fire,
                                                step.fire_mask, now_ms, timing);
  if (got.send) push_mask(&out, got.mask);
  if (step.fire && !got.swallow_fire) push_mask(&out, step.fire_mask);
  out.wake_ms = dispatch_wake(*engine, *rep, repeats, now_ms, timing);
  return out;
}

ChordDispatch chord_dispatch_step(ChordEngine *engine, ChordRepeat *rep, uint16_t mask,
                                  uint32_t now_ms, ChordPeakRepeats peak_repeats,
                                  const ChordTiming &timing) {
  ChordDispatch out{};
  if (engine == nullptr || rep == nullptr) return out;
  const ChordStep step = chord_engine_step(engine, mask, now_ms, timing);
  return finish_dispatch(engine, rep, step, now_ms, peak_repeats, timing);
}

ChordDispatch chord_dispatch_set_mode(ChordEngine *engine, ChordRepeat *rep, ChordFireMode mode,
                                      uint32_t now_ms, ChordPeakRepeats peak_repeats,
                                      const ChordTiming &timing) {
  ChordDispatch out{};
  if (engine == nullptr || rep == nullptr) return out;
  const ChordStep step = chord_engine_set_mode(engine, mode, now_ms);
  return finish_dispatch(engine, rep, step, now_ms, peak_repeats, timing);
}
