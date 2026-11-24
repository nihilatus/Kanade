#include "chord_core.h"

#include <string.h>

#include "chord_timing.h"

static const char *const kKeyNames[] = {
#define CHORD_KEY(name) #name,
#include "chord_keys.inc"
#undef CHORD_KEY
};

static_assert(sizeof(kKeyNames) / sizeof(kKeyNames[0]) == kChordKeyCount,
              "chord_keys.inc matches kChordKeyCount");

const char *chord_key_name(int index) {
  if (index < 0 || index >= kChordKeyCount) return nullptr;
  return kKeyNames[index];
}

int chord_key_index(const char *name) {
  if (name == nullptr) return -1;
  for (int i = 0; i < kChordKeyCount; ++i) {
    if (strcmp(name, kKeyNames[i]) == 0) return i;
  }
  return -1;
}

void chord_format_mask(uint16_t mask, char *buf, size_t buflen) {
  if (buf == nullptr || buflen == 0) return;
  buf[0] = '\0';
  size_t used = 0;
  for (int i = 0; i < kChordKeyCount; ++i) {
    if ((mask & static_cast<uint16_t>(1u << i)) == 0) continue;
    const char *name = chord_key_name(i);
    if (name == nullptr) continue;
    const size_t len = strlen(name);
    const size_t extra = used == 0 ? 0 : 1;
    if (used + extra + len + 1 > buflen) break;
    if (extra != 0) buf[used++] = '+';
    memcpy(buf + used, name, len);
    used += len;
    buf[used] = '\0';
  }
  if (used == 0 && buflen > 1) {
    buf[0] = '-';
    buf[1] = '\0';
  }
}

static uint8_t popcount16(uint16_t value) {
  uint8_t n = 0;
  while (value != 0) {
    n = static_cast<uint8_t>(n + (value & 1u));
    value = static_cast<uint16_t>(value >> 1);
  }
  return n;
}

int chord_find_rule(const ChordRule *rules, size_t count, uint16_t mask) {
  if (rules == nullptr) return -1;
  int best = -1;
  int best_req = -1;
  int best_opt = 255;
  uint16_t best_id = 0xFFFF;

  for (size_t i = 0; i < count; ++i) {
    const ChordRule &row = rules[i];
    if ((row.required & mask) != row.required) continue;
    const uint16_t allowed = static_cast<uint16_t>(row.required | row.optional);
    if ((mask & static_cast<uint16_t>(~allowed)) != 0) continue;

    const int req_n = popcount16(row.required);
    const int opt_n = popcount16(row.optional);
    const bool better = best < 0 || req_n > best_req ||
                        (req_n == best_req && opt_n < best_opt) ||
                        (req_n == best_req && opt_n == best_opt && row.id < best_id);
    if (!better) continue;
    best = static_cast<int>(i);
    best_req = req_n;
    best_opt = opt_n;
    best_id = row.id;
  }
  return best;
}

void chord_peak_clear(ChordPeak *peak) {
  if (peak == nullptr) return;
  peak->mask = 0;
  peak->count = 0;
}

void chord_note_snapshot(ChordPeak *peak, uint16_t mask) {
  if (peak == nullptr) return;
  const uint8_t count = popcount16(mask);
  if (count > peak->count || (count == peak->count && mask != peak->mask)) {
    peak->mask = mask;
    peak->count = count;
  }
}

bool chord_peak_broken(const ChordPeak &peak, uint16_t mask) {
  return peak.count > 0 && (mask & peak.mask) != peak.mask;
}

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
  sent.mask = engine->spent;
  sent.count = popcount16(engine->spent);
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
        if (gap < chord_timing_bounce_from(timing) && release_guard_same_chord(engine->peak, mask)) {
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
      if (engine->suppress_empty && (now_ms - engine->guard_since) >= chord_timing_bounce_from(timing)) {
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

static bool is_plain_char(unsigned char c) { return c >= 0x21 && c <= 0x7E; }

static bool named_key(const char *token, ChordKeyKind *kind, uint8_t *code) {
  struct Item {
    const char *name;
    ChordKeyKind kind;
    uint8_t code;
  };
  // Raw codes are USB HID Keyboard/Keypad usages (pressRaw). The others keep
  // the existing kind and a zero code so the firmware maps them itself.
  // Eisuu is LANG2 (0x91), the macOS JIS 英数 key; Windows often ignores it.
  // Hankaku, Muhenkan, Henkan, and Kana are the JIS-profile usages. Windows
  // maps them when the host keyboard type matches Kanade's layout. Only JIS
  // is implemented. host_layout may rewrite the usage before the report.
  static const Item kNamed[] = {
      {"Backspace", ChordKeyKind::Backspace, 0},
      {"Space", ChordKeyKind::Space, 0},
      {"Enter", ChordKeyKind::Enter, 0},
      {"Esc", ChordKeyKind::Esc, 0},
      {"ESC", ChordKeyKind::Esc, 0},
      {"[ESC]", ChordKeyKind::Esc, 0},
      {"Up", ChordKeyKind::Up, 0},
      {"Down", ChordKeyKind::Down, 0},
      {"Left", ChordKeyKind::Left, 0},
      {"Right", ChordKeyKind::Right, 0},
      {"Tab", ChordKeyKind::Tab, 0},
      {"Hankaku", ChordKeyKind::Raw, 0x35},
      {"Henkan", ChordKeyKind::Raw, 0x8A},
      {"Muhenkan", ChordKeyKind::Raw, 0x8B},
      {"Kana", ChordKeyKind::Raw, 0x88},
      {"Eisuu", ChordKeyKind::Raw, 0x91},
      {"Yen", ChordKeyKind::Raw, 0x89},
      {"Ro", ChordKeyKind::Raw, 0x87},
      {"Delete", ChordKeyKind::Raw, 0x4C},
      {"Insert", ChordKeyKind::Raw, 0x49},
      {"Home", ChordKeyKind::Raw, 0x4A},
      {"End", ChordKeyKind::Raw, 0x4D},
      {"PageUp", ChordKeyKind::Raw, 0x4B},
      {"PageDown", ChordKeyKind::Raw, 0x4E},
      {"CapsLock", ChordKeyKind::Raw, 0x39},
      {"F1", ChordKeyKind::Raw, 0x3A},
      {"F2", ChordKeyKind::Raw, 0x3B},
      {"F3", ChordKeyKind::Raw, 0x3C},
      {"F4", ChordKeyKind::Raw, 0x3D},
      {"F5", ChordKeyKind::Raw, 0x3E},
      {"F6", ChordKeyKind::Raw, 0x3F},
      {"F7", ChordKeyKind::Raw, 0x40},
      {"F8", ChordKeyKind::Raw, 0x41},
      {"F9", ChordKeyKind::Raw, 0x42},
      {"F10", ChordKeyKind::Raw, 0x43},
      {"F11", ChordKeyKind::Raw, 0x44},
      {"F12", ChordKeyKind::Raw, 0x45},
  };
  for (const Item &item : kNamed) {
    if (strcmp(token, item.name) == 0) {
      *kind = item.kind;
      *code = item.code;
      return true;
    }
  }
  return false;
}

static bool modifier_kind(const char *word, ChordKeyKind *kind) {
  if (strcmp(word, "Shift") == 0) {
    *kind = ChordKeyKind::Shift;
    return true;
  }
  if (strcmp(word, "Ctrl") == 0) {
    *kind = ChordKeyKind::Ctrl;
    return true;
  }
  if (strcmp(word, "Alt") == 0) {
    *kind = ChordKeyKind::Alt;
    return true;
  }
  if (strcmp(word, "Gui") == 0) {
    *kind = ChordKeyKind::Gui;
    return true;
  }
  return false;
}

static void add_skip(ChordRecipe *out, const char *token, size_t length, bool too_long) {
  out->skip_total++;
  if (out->skip_count >= kChordSkipCap) {
    out->overflow_skips = true;
    return;
  }
  ChordSkip &skip = out->skips[out->skip_count++];
  skip.length = length;
  skip.too_long = too_long;
  skip.text[0] = '\0';
  if (!too_long && token != nullptr) {
    size_t n = length;
    if (n >= sizeof(skip.text)) n = sizeof(skip.text) - 1;
    memcpy(skip.text, token, n);
    skip.text[n] = '\0';
  }
}

static bool put_event(ChordRecipe *out, ChordEvOp op, ChordKeyKind key, uint8_t code,
                      uint8_t gap_after_ms) {
  if (out->count >= kChordRecipeCap) {
    out->failed = true;
    return false;
  }
  ChordEvent &event = out->events[out->count++];
  event.op = op;
  event.key = key;
  event.code = code;
  event.gap_after_ms = gap_after_ms;
  return true;
}

// True when the token contains '+' and is not the lone plus character.
// A handled token is either appended or recorded as a skip.
static bool take_combo(ChordRecipe *out, const char *token) {
  if (strchr(token, '+') == nullptr) return false;
  if (token[0] == '+' && token[1] == '\0') return false;

  char buf[kChordTokenMax + 1];
  const size_t len = strlen(token);
  if (len == 0 || len > kChordTokenMax) {
    add_skip(out, token, len, true);
    return true;
  }
  memcpy(buf, token, len + 1);

  char *parts[6];
  int n = 0;
  char *cursor = buf;
  while (n < 6) {
    parts[n++] = cursor;
    char *plus = strchr(cursor, '+');
    if (plus == nullptr) break;
    // "Shift++" keeps a final "+" as its own part.
    if (plus[1] == '\0') break;
    *plus = '\0';
    cursor = plus + 1;
  }
  const bool last_is_plus = cursor[0] == '+' && cursor[1] == '\0';
  if (n < 2 || (strchr(cursor, '+') != nullptr && !last_is_plus) || n - 1 > 4) {
    add_skip(out, token, len, false);
    return true;
  }

  ChordKeyKind mods[4];
  for (int i = 0; i < n - 1; ++i) {
    if (!modifier_kind(parts[i], &mods[i])) {
      add_skip(out, token, len, false);
      return true;
    }
  }

  ChordKeyKind key_kind = ChordKeyKind::Char;
  uint8_t key_code = 0;
  const char *last = parts[n - 1];
  if (last[0] != '\0' && last[1] == '\0' && is_plain_char(static_cast<unsigned char>(last[0]))) {
    key_kind = ChordKeyKind::Char;
    key_code = static_cast<uint8_t>(last[0]);
  } else if (!named_key(last, &key_kind, &key_code)) {
    add_skip(out, token, len, false);
    return true;
  }

  const size_t presses = static_cast<size_t>(n - 1) + 1;
  const size_t room = kChordRecipeCap - out->count;
  if (presses + 1 > room) {
    out->failed = true;
    return true;
  }
  for (int i = 0; i < n - 1; ++i) {
    if (!put_event(out, ChordEvOp::Press, mods[i], 0, kChordGapNone)) return true;
  }
  if (!put_event(out, ChordEvOp::Press, key_kind, key_code, kChordTapGapMs)) return true;
  if (!put_event(out, ChordEvOp::ReleaseAll, ChordKeyKind::Char, 0, kChordTapGapMs)) return true;
  return true;
}

// *abort_recipe means the whole recipe does not fit. A skip leaves it false
// so the caller keeps going. The bool return is not used.
static bool take_token(ChordRecipe *out, const char *token, bool *abort_recipe) {
  *abort_recipe = false;
  const size_t room = kChordRecipeCap - out->count;

  ChordKeyKind named = ChordKeyKind::Char;
  uint8_t named_code = 0;
  if (named_key(token, &named, &named_code)) {
    if (room < 2) {
      *abort_recipe = true;
      return false;
    }
    if (!put_event(out, ChordEvOp::Press, named, named_code, kChordTapGapMs) ||
        !put_event(out, ChordEvOp::ReleaseAll, ChordKeyKind::Char, 0, kChordTapGapMs)) {
      *abort_recipe = true;
      return false;
    }
    return true;
  }

  if (take_combo(out, token)) {
    if (out->failed) *abort_recipe = true;
    return !out->failed;
  }

  const size_t len = strlen(token);
  // One Write per byte. HID turns each Write into press then release, and that
  // release already waits the Write's tap gap. A trailing ReleaseAll would be
  // a second release report. Named and combo tokens still end on ReleaseAll.
  if (len > room) {
    *abort_recipe = true;
    return false;
  }
  for (size_t i = 0; i < len; ++i) {
    if (!is_plain_char(static_cast<unsigned char>(token[i]))) {
      add_skip(out, token, len, false);
      return true;
    }
  }
  for (size_t i = 0; i < len; ++i) {
    if (!put_event(out, ChordEvOp::Write, ChordKeyKind::Char, static_cast<uint8_t>(token[i]),
                   kChordTapGapMs)) {
      *abort_recipe = true;
      return false;
    }
  }
  return true;
}

bool chord_parse_recipe(const char *recipe, ChordRecipe *out) {
  if (out == nullptr) return false;
  out->count = 0;
  out->skip_count = 0;
  out->skip_total = 0;
  out->overflow_skips = false;
  out->failed = false;
  if (recipe == nullptr) return false;

  const char *p = recipe;
  while (*p != '\0') {
    while (*p == ' ') ++p;
    if (*p == '\0') break;
    const char *start = p;
    while (*p != '\0' && *p != ' ') ++p;
    const size_t len = static_cast<size_t>(p - start);
    if (len == 0 || len > kChordTokenMax) {
      add_skip(out, nullptr, len, true);
      continue;
    }
    if (out->count >= kChordRecipeCap) {
      out->failed = true;
      out->count = 0;
      return false;
    }
    char token[kChordTokenMax + 1];
    memcpy(token, start, len);
    token[len] = '\0';
    bool abort_recipe = false;
    take_token(out, token, &abort_recipe);
    if (abort_recipe) {
      out->failed = true;
      out->count = 0;
      return false;
    }
  }
  return !out->failed;
}
