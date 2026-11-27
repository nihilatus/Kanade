#include "chord_core.h"
#include "host_layout.h"
#include "../support/chord_csv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unity.h>

static ChordEvent ev_write(char c) {
  ChordEvent event;
  event.op = ChordEvOp::Write;
  event.key = ChordKeyKind::Char;
  event.code = static_cast<uint8_t>(c);
  event.gap_after_ms = kChordTapGapMs;
  return event;
}

static ChordEvent ev_press(ChordKeyKind key, uint8_t code, uint8_t gap) {
  ChordEvent event;
  event.op = ChordEvOp::Press;
  event.key = key;
  event.code = code;
  event.gap_after_ms = gap;
  return event;
}

static ChordEvent ev_release(uint8_t gap) {
  ChordEvent event;
  event.op = ChordEvOp::ReleaseAll;
  event.key = ChordKeyKind::Char;
  event.code = 0;
  event.gap_after_ms = gap;
  return event;
}

static void expect_events(const char *label, const ChordEvent *want, size_t count) {
  ChordRecipe got;
  TEST_ASSERT_TRUE_MESSAGE(chord_parse_recipe(label, &got), label);
  TEST_ASSERT_FALSE_MESSAGE(got.failed, label);
  TEST_ASSERT_EQUAL_INT_MESSAGE(0, static_cast<int>(got.skip_count), label);
  TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(count), static_cast<int>(got.count), label);
  TEST_ASSERT_FALSE_MESSAGE(got.overflow_skips, label);
  for (size_t i = 0; i < count; ++i) {
    char msg[80];
    snprintf(msg, sizeof(msg), "%s [%u]", label, static_cast<unsigned>(i));
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(want[i].op), static_cast<int>(got.events[i].op),
                                  msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(want[i].key),
                                  static_cast<int>(got.events[i].key), msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(want[i].code, got.events[i].code, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(want[i].gap_after_ms, got.events[i].gap_after_ms, msg);
  }
}

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

extern "C" void test_recipe_shapes(void) {
  TEST_ASSERT_FALSE(chord_parse_recipe(nullptr, nullptr));
  ChordRecipe empty;
  TEST_ASSERT_FALSE(chord_parse_recipe(nullptr, &empty));
  TEST_ASSERT_FALSE(empty.failed);
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(empty.count));

  const ChordEvent a[] = {ev_write('a')};
  expect_events("a", a, 1);
  const ChordEvent nn[] = {ev_write('n'), ev_write('n')};
  expect_events("nn", nn, 2);
  const ChordEvent kome[] = {ev_write('k'), ev_write('o'), ev_write('m'), ev_write('e')};
  expect_events("kome", kome, 4);

  struct Named {
    const char *text;
    ChordKeyKind kind;
  };
  const Named named[] = {
      {"Backspace", ChordKeyKind::Backspace},
      {"Space", ChordKeyKind::Space},
      {"Enter", ChordKeyKind::Enter},
      {"[ESC]", ChordKeyKind::Esc},
      {"Up", ChordKeyKind::Up},
      {"Down", ChordKeyKind::Down},
      {"Left", ChordKeyKind::Left},
      {"Right", ChordKeyKind::Right},
  };
  for (const Named &item : named) {
    const ChordEvent want[] = {ev_press(item.kind, 0, kChordTapGapMs), ev_release(kChordTapGapMs)};
    expect_events(item.text, want, 2);
  }

  const ChordEvent shift1[] = {ev_press(ChordKeyKind::Shift, 0, 0),
                               ev_press(ChordKeyKind::Char, '1', kChordTapGapMs),
                               ev_release(kChordTapGapMs)};
  expect_events("Shift+1", shift1, 3);
  const ChordEvent ctrli[] = {ev_press(ChordKeyKind::Ctrl, 0, 0),
                              ev_press(ChordKeyKind::Char, 'i', kChordTapGapMs),
                              ev_release(kChordTapGapMs)};
  expect_events("Ctrl+i", ctrli, 3);

  const ChordEvent spaced[] = {ev_write('z'), ev_write('.'), ev_write('z'), ev_write('.')};
  expect_events("z . z .", spaced, 4);
  const ChordEvent zbracket[] = {ev_write('z'), ev_write('[')};
  expect_events("z [", zbracket, 2);

  const ChordEvent plus[] = {ev_write('+')};
  expect_events("+", plus, 1);
  const ChordEvent shift_plus[] = {ev_press(ChordKeyKind::Shift, 0, 0),
                                   ev_press(ChordKeyKind::Char, '+', kChordTapGapMs),
                                   ev_release(kChordTapGapMs)};
  expect_events("Shift++", shift_plus, 3);

  struct RawKey {
    const char *text;
    uint8_t usage;
  };
  const RawKey raw[] = {
      {"Hankaku", 0x35}, {"Henkan", 0x8A}, {"Muhenkan", 0x8B}, {"Kana", 0x88},     {"Eisuu", 0x91},
      {"Yen", 0x89},     {"Ro", 0x87},     {"Delete", 0x4C},   {"Insert", 0x49},   {"Home", 0x4A},
      {"End", 0x4D},     {"PageUp", 0x4B}, {"PageDown", 0x4E}, {"CapsLock", 0x39}, {"F1", 0x3A},
      {"F2", 0x3B},      {"F3", 0x3C},     {"F4", 0x3D},       {"F5", 0x3E},       {"F6", 0x3F},
      {"F7", 0x40},      {"F8", 0x41},     {"F9", 0x42},       {"F10", 0x43},      {"F11", 0x44},
      {"F12", 0x45},
  };
  for (const RawKey &item : raw) {
    const ChordEvent want[] = {ev_press(ChordKeyKind::Raw, item.usage, kChordTapGapMs),
                               ev_release(kChordTapGapMs)};
    expect_events(item.text, want, 2);
  }
  const ChordEvent shift_henkan[] = {ev_press(ChordKeyKind::Shift, 0, 0),
                                     ev_press(ChordKeyKind::Raw, 0x8A, kChordTapGapMs),
                                     ev_release(kChordTapGapMs)};
  expect_events("Shift+Henkan", shift_henkan, 3);
  const ChordEvent ctrl_f1[] = {ev_press(ChordKeyKind::Ctrl, 0, 0),
                                ev_press(ChordKeyKind::Raw, 0x3A, kChordTapGapMs),
                                ev_release(kChordTapGapMs)};
  expect_events("Ctrl+F1", ctrl_f1, 3);
  const ChordEvent four_mods[] = {ev_press(ChordKeyKind::Ctrl, 0, 0),
                                  ev_press(ChordKeyKind::Alt, 0, 0),
                                  ev_press(ChordKeyKind::Shift, 0, 0),
                                  ev_press(ChordKeyKind::Gui, 0, 0),
                                  ev_press(ChordKeyKind::Raw, 0x4E, kChordTapGapMs),
                                  ev_release(kChordTapGapMs)};
  expect_events("Ctrl+Alt+Shift+Gui+PageDown", four_mods, 6);
}

extern "C" void test_skip_overflow_is_flagged(void) {
  char recipe[80];
  size_t n = 0;
  for (int i = 0; i < 33; ++i) {
    if (i > 0) recipe[n++] = ' ';
    recipe[n++] = '\x7f';
  }
  recipe[n] = '\0';

  ChordRecipe got;
  TEST_ASSERT_TRUE(chord_parse_recipe(recipe, &got));
  TEST_ASSERT_FALSE(got.failed);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordSkipCap), static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordSkipCap) + 1, static_cast<int>(got.skip_total));
  TEST_ASSERT_TRUE(got.overflow_skips);

  n = 0;
  for (int i = 0; i < static_cast<int>(kChordSkipCap); ++i) {
    if (i > 0) recipe[n++] = ' ';
    recipe[n++] = '\x7f';
  }
  recipe[n] = '\0';
  TEST_ASSERT_TRUE(chord_parse_recipe(recipe, &got));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordSkipCap), static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordSkipCap), static_cast<int>(got.skip_total));
  TEST_ASSERT_FALSE(got.overflow_skips);
}

extern "C" void test_recipe_that_does_not_fit_fails(void) {
  char recipe[160];
  size_t n = 0;
  // 49 "aa" tokens are 98 Writes, one past the 96-event cap.
  for (int i = 0; i < 49; ++i) {
    if (i > 0) recipe[n++] = ' ';
    recipe[n++] = 'a';
    recipe[n++] = 'a';
  }
  recipe[n] = '\0';

  ChordRecipe got;
  TEST_ASSERT_FALSE(chord_parse_recipe(recipe, &got));
  TEST_ASSERT_TRUE(got.failed);
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_total));

  n = 0;
  // 47 "aa" tokens fill 94 events. Shift+a needs 3 more and does not fit.
  for (int i = 0; i < 47; ++i) {
    if (i > 0) recipe[n++] = ' ';
    recipe[n++] = 'a';
    recipe[n++] = 'a';
  }
  recipe[n++] = ' ';
  const char *combo = "Shift+a";
  memcpy(recipe + n, combo, 7);
  n += 7;
  recipe[n] = '\0';
  TEST_ASSERT_FALSE(chord_parse_recipe(recipe, &got));
  TEST_ASSERT_TRUE(got.failed);
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_total));
}

extern "C" void test_recipe_token_and_cap_bounds(void) {
  const ChordEvent shift_plus[] = {ev_press(ChordKeyKind::Shift, 0, 0),
                                   ev_press(ChordKeyKind::Char, '+', kChordTapGapMs),
                                   ev_release(kChordTapGapMs)};
  expect_events("Shift++", shift_plus, 3);

  char plain23[24];
  memset(plain23, 'a', 23);
  plain23[23] = '\0';
  ChordEvent want23[23];
  for (int i = 0; i < 23; ++i) want23[i] = ev_write('a');
  expect_events(plain23, want23, 23);

  char plain24[28];
  memset(plain24, 'b', 24);
  plain24[24] = ' ';
  plain24[25] = 'a';
  plain24[26] = '\0';
  ChordRecipe got;
  TEST_ASSERT_TRUE(chord_parse_recipe(plain24, &got));
  TEST_ASSERT_FALSE(got.failed);
  TEST_ASSERT_FALSE(got.overflow_skips);
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_total));
  TEST_ASSERT_EQUAL_INT(25, static_cast<int>(got.count));
  for (int i = 0; i < 24; ++i) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordEvOp::Write), static_cast<int>(got.events[i].op));
    TEST_ASSERT_EQUAL_INT('b', got.events[i].code);
  }
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordEvOp::Write), static_cast<int>(got.events[24].op));
  TEST_ASSERT_EQUAL_INT('a', got.events[24].code);

  char plain63[kChordTokenMax + 1];
  memset(plain63, 'c', kChordTokenMax);
  plain63[kChordTokenMax] = '\0';
  TEST_ASSERT_TRUE(chord_parse_recipe(plain63, &got));
  TEST_ASSERT_FALSE(got.failed);
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_total));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordTokenMax), static_cast<int>(got.count));
  for (size_t i = 0; i < kChordTokenMax; ++i) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordEvOp::Write), static_cast<int>(got.events[i].op));
    TEST_ASSERT_EQUAL_INT('c', got.events[i].code);
  }

  char long64[kChordTokenMax + 4];
  memset(long64, 'b', kChordTokenMax + 1);
  long64[kChordTokenMax + 1] = ' ';
  long64[kChordTokenMax + 2] = 'a';
  long64[kChordTokenMax + 3] = '\0';
  TEST_ASSERT_TRUE(chord_parse_recipe(long64, &got));
  TEST_ASSERT_FALSE(got.failed);
  TEST_ASSERT_FALSE(got.overflow_skips);
  TEST_ASSERT_EQUAL_INT(1, static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(1, static_cast<int>(got.skip_total));
  TEST_ASSERT_TRUE(got.skips[0].too_long);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordTokenMax) + 1,
                        static_cast<int>(got.skips[0].length));
  TEST_ASSERT_EQUAL_STRING("", got.skips[0].text);
  TEST_ASSERT_EQUAL_INT(1, static_cast<int>(got.count));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordEvOp::Write), static_cast<int>(got.events[0].op));
  TEST_ASSERT_EQUAL_INT('a', got.events[0].code);

  char truncated[32];
  memset(truncated, '\x7f', 30);
  truncated[30] = '\0';
  TEST_ASSERT_TRUE(chord_parse_recipe(truncated, &got));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.count));
  TEST_ASSERT_EQUAL_INT(1, static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(1, static_cast<int>(got.skip_total));
  TEST_ASSERT_FALSE(got.skips[0].too_long);
  TEST_ASSERT_EQUAL_INT(30, static_cast<int>(got.skips[0].length));
  TEST_ASSERT_EQUAL_INT(23, static_cast<int>(strlen(got.skips[0].text)));

  char fit[200];
  size_t n = 0;
  for (int i = 0; i < static_cast<int>(kChordRecipeCap); ++i) {
    if (i > 0) fit[n++] = ' ';
    fit[n++] = 'a';
  }
  fit[n] = '\0';
  TEST_ASSERT_TRUE(chord_parse_recipe(fit, &got));
  TEST_ASSERT_FALSE(got.failed);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordRecipeCap), static_cast<int>(got.count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT('a', got.events[0].code);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordEvOp::Write),
                        static_cast<int>(got.events[kChordRecipeCap - 1].op));
  TEST_ASSERT_EQUAL_INT('a', got.events[kChordRecipeCap - 1].code);

  fit[n++] = ' ';
  fit[n++] = 'a';
  fit[n] = '\0';
  TEST_ASSERT_FALSE(chord_parse_recipe(fit, &got));
  TEST_ASSERT_TRUE(got.failed);
  TEST_ASSERT_FALSE(got.overflow_skips);
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(got.count));

  char skips[80];
  n = 0;
  for (int i = 0; i < static_cast<int>(kChordSkipCap) + 1; ++i) {
    if (i > 0) skips[n++] = ' ';
    skips[n++] = '\x7f';
  }
  skips[n++] = ' ';
  skips[n++] = 'z';
  skips[n] = '\0';
  TEST_ASSERT_TRUE(chord_parse_recipe(skips, &got));
  TEST_ASSERT_FALSE(got.failed);
  TEST_ASSERT_TRUE(got.overflow_skips);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordSkipCap), static_cast<int>(got.skip_count));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(kChordSkipCap) + 1, static_cast<int>(got.skip_total));
  TEST_ASSERT_FALSE(got.skips[0].too_long);
  TEST_ASSERT_EQUAL_INT(1, static_cast<int>(got.skips[0].length));
  TEST_ASSERT_EQUAL_INT(1, static_cast<int>(got.count));
  TEST_ASSERT_EQUAL_INT('z', got.events[0].code);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordEvOp::Write), static_cast<int>(got.events[0].op));
}

static int hex_nibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static bool unescape_field(const char *src, char *dest, size_t cap, size_t *out_len) {
  size_t w = 0;
  for (size_t i = 0; src[i] != '\0'; ++i) {
    unsigned char c = static_cast<unsigned char>(src[i]);
    if (c == '\\') {
      const unsigned char mark = static_cast<unsigned char>(src[++i]);
      if (mark == '\0') return false;
      if (mark == '\\') {
        c = '\\';
      } else if (mark == 't') {
        c = '\t';
      } else if (mark == 'n') {
        c = '\n';
      } else if (mark == 'r') {
        c = '\r';
      } else if (mark == 'x') {
        const int hi = hex_nibble(src[i + 1]);
        const int lo = hex_nibble(src[i + 2]);
        if (hi < 0 || lo < 0) return false;
        c = static_cast<unsigned char>((hi << 4) | lo);
        i += 2;
      } else {
        return false;
      }
    }
    if (w + 1 >= cap) return false;
    dest[w++] = static_cast<char>(c);
  }
  dest[w] = '\0';
  *out_len = w;
  return true;
}

static bool split_tabs(char *line, char **fields) {
  fields[0] = line;
  int n = 1;
  for (char *p = line; *p != '\0'; ++p) {
    if (*p != '\t') continue;
    if (n >= 6) return false;
    *p = '\0';
    fields[n++] = p + 1;
  }
  return n == 6;
}

static bool split_limit(char *text, char delim, char **parts, int limit) {
  parts[0] = text;
  int got = 1;
  for (char *p = text; *p != '\0'; ++p) {
    if (*p != delim) continue;
    *p = '\0';
    parts[got++] = p + 1;
    if (got == limit) return true;
  }
  return got == limit;
}

static bool parse_flag(const char *text, bool *out) {
  if (strcmp(text, "0") == 0) {
    *out = false;
    return true;
  }
  if (strcmp(text, "1") == 0) {
    *out = true;
    return true;
  }
  return false;
}

static bool parse_int(const char *text, int *out, int min_value, int max_value) {
  if (text[0] == '\0') return false;
  char *end = nullptr;
  const long value = strtol(text, &end, 10);
  if (end == text || *end != '\0' || value < min_value || value > max_value) return false;
  *out = static_cast<int>(value);
  return true;
}

static bool kind_from_name(const char *name, ChordKeyKind *kind) {
  static const struct {
    const char *name;
    ChordKeyKind kind;
  } kKinds[] = {
      {"Char", ChordKeyKind::Char},   {"Shift", ChordKeyKind::Shift},
      {"Ctrl", ChordKeyKind::Ctrl},   {"Alt", ChordKeyKind::Alt},
      {"Gui", ChordKeyKind::Gui},     {"Backspace", ChordKeyKind::Backspace},
      {"Space", ChordKeyKind::Space}, {"Enter", ChordKeyKind::Enter},
      {"Esc", ChordKeyKind::Esc},     {"Up", ChordKeyKind::Up},
      {"Down", ChordKeyKind::Down},   {"Left", ChordKeyKind::Left},
      {"Right", ChordKeyKind::Right}, {"Tab", ChordKeyKind::Tab},
      {"Raw", ChordKeyKind::Raw},
  };
  for (const auto &item : kKinds) {
    if (strcmp(name, item.name) == 0) {
      *kind = item.kind;
      return true;
    }
  }
  return false;
}

static bool parse_one_event(char *text, ChordEvent *event) {
  char *parts[4];
  if (!split_limit(text, ':', parts, 4)) return false;
  if (strcmp(parts[0], "W") == 0) event->op = ChordEvOp::Write;
  else if (strcmp(parts[0], "P") == 0) event->op = ChordEvOp::Press;
  else if (strcmp(parts[0], "R") == 0) event->op = ChordEvOp::ReleaseAll;
  else return false;
  if (!kind_from_name(parts[1], &event->key)) return false;
  int code = 0;
  int gap = 0;
  if (!parse_int(parts[2], &code, 0, 255) || !parse_int(parts[3], &gap, 0, 255)) return false;
  event->code = static_cast<uint8_t>(code);
  event->gap_after_ms = static_cast<uint8_t>(gap);
  return true;
}

static bool vector_line_ok(char *line, int line_no) {
  char *fields[6];
  if (!split_tabs(line, fields)) {
    snprintf(g_error, sizeof(g_error), "line %d: expected 6 fields", line_no);
    return false;
  }
  const char *name = fields[0];
  char recipe[512];
  size_t recipe_len = 0;
  if (!unescape_field(fields[1], recipe, sizeof(recipe), &recipe_len)) {
    snprintf(g_error, sizeof(g_error), "line %d %s: bad recipe escape", line_no, name);
    return false;
  }
  bool want_failed = false;
  bool want_overflow = false;
  if (!parse_flag(fields[2], &want_failed) || !parse_flag(fields[3], &want_overflow)) {
    snprintf(g_error, sizeof(g_error), "line %d %s: bad flag", line_no, name);
    return false;
  }

  ChordEvent want_events[kChordRecipeCap];
  size_t want_count = 0;
  if (fields[4][0] != '\0') {
    char *cursor = fields[4];
    while (cursor != nullptr) {
      char *semi = strchr(cursor, ';');
      if (semi != nullptr) *semi = '\0';
      if (cursor[0] == '\0' || want_count >= kChordRecipeCap ||
          !parse_one_event(cursor, &want_events[want_count])) {
        snprintf(g_error, sizeof(g_error), "line %d %s: bad event", line_no, name);
        return false;
      }
      ++want_count;
      cursor = semi == nullptr ? nullptr : semi + 1;
    }
  }

  struct WantSkip {
    size_t length;
    bool too_long;
    char text[24];
  };
  WantSkip want_skips[kChordSkipCap];
  size_t want_skip_count = 0;
  if (fields[5][0] != '\0') {
    char *cursor = fields[5];
    while (cursor != nullptr) {
      char *semi = strchr(cursor, ';');
      if (semi != nullptr) *semi = '\0';
      char *parts[3];
      int length = 0;
      bool too_long = false;
      size_t text_len = 0;
      if (cursor[0] == '\0' || want_skip_count >= kChordSkipCap ||
          !split_limit(cursor, ':', parts, 3) || !parse_int(parts[0], &length, 0, 1000) ||
          !parse_flag(parts[1], &too_long) ||
          !unescape_field(parts[2], want_skips[want_skip_count].text,
                          sizeof(want_skips[want_skip_count].text), &text_len)) {
        snprintf(g_error, sizeof(g_error), "line %d %s: bad skip", line_no, name);
        return false;
      }
      want_skips[want_skip_count].length = static_cast<size_t>(length);
      want_skips[want_skip_count].too_long = too_long;
      ++want_skip_count;
      cursor = semi == nullptr ? nullptr : semi + 1;
    }
  }

  ChordRecipe got;
  const bool parsed_ok = chord_parse_recipe(recipe, &got);
  if (parsed_ok == want_failed || got.failed != want_failed ||
      got.overflow_skips != want_overflow) {
    snprintf(g_error, sizeof(g_error), "line %d %s: ok %d failed %d/%d overflow %d/%d", line_no,
             name, parsed_ok ? 1 : 0, got.failed ? 1 : 0, want_failed ? 1 : 0,
             got.overflow_skips ? 1 : 0, want_overflow ? 1 : 0);
    return false;
  }
  if (got.count != want_count) {
    snprintf(g_error, sizeof(g_error), "line %d %s: event count %u want %u", line_no, name,
             static_cast<unsigned>(got.count), static_cast<unsigned>(want_count));
    return false;
  }
  for (size_t i = 0; i < want_count; ++i) {
    const ChordEvent &have = got.events[i];
    const ChordEvent &want = want_events[i];
    if (have.op != want.op || have.key != want.key || have.code != want.code ||
        have.gap_after_ms != want.gap_after_ms) {
      snprintf(g_error, sizeof(g_error), "line %d %s: event %u differs", line_no, name,
               static_cast<unsigned>(i));
      return false;
    }
  }
  if (got.skip_count != want_skip_count) {
    snprintf(g_error, sizeof(g_error), "line %d %s: skip count %u want %u", line_no, name,
             static_cast<unsigned>(got.skip_count), static_cast<unsigned>(want_skip_count));
    return false;
  }
  if (!want_overflow && got.skip_total != want_skip_count) {
    snprintf(g_error, sizeof(g_error), "line %d %s: skip total %u want %u", line_no, name,
             static_cast<unsigned>(got.skip_total), static_cast<unsigned>(want_skip_count));
    return false;
  }
  for (size_t i = 0; i < want_skip_count; ++i) {
    const ChordSkip &have = got.skips[i];
    const WantSkip &want = want_skips[i];
    if (have.length != want.length || have.too_long != want.too_long ||
        strcmp(have.text, want.text) != 0) {
      snprintf(g_error, sizeof(g_error), "line %d %s: skip %u differs", line_no, name,
               static_cast<unsigned>(i));
      return false;
    }
  }
  (void)recipe_len;
  return true;
}

extern "C" void test_shared_recipe_vectors(void) {
  static const char *kPaths[] = {
      "test/recipe_vectors.tsv",
      "../test/recipe_vectors.tsv",
      "../../test/recipe_vectors.tsv",
      "../../../test/recipe_vectors.tsv",
  };
  FILE *file = nullptr;
  for (const char *path : kPaths) {
    file = fopen(path, "rb");
    if (file != nullptr) break;
  }
  if (file == nullptr) {
    TEST_FAIL_MESSAGE("could not open test/recipe_vectors.tsv");
    return;
  }

  int cases = 0;
  int line_no = 0;
  bool ok = true;
  char line[2048];
  while (fgets(line, sizeof(line), file) != nullptr) {
    ++line_no;
    if (strchr(line, '\n') == nullptr && strchr(line, '\r') == nullptr && feof(file) == 0) {
      snprintf(g_error, sizeof(g_error), "line %d is longer than the reader", line_no);
      ok = false;
      break;
    }
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = '\0';
    if (line[0] == '\0' || line[0] == '#') continue;
    if (!vector_line_ok(line, line_no)) {
      ok = false;
      break;
    }
    ++cases;
  }
  fclose(file);
  if (!ok) TEST_FAIL_MESSAGE(g_error);
  TEST_ASSERT_TRUE_MESSAGE(cases > 0, "recipe vector file has no cases");
}

extern "C" void test_each_csv_output_parses(void) {
  if (g_count == 0) TEST_ASSERT_TRUE_MESSAGE(load_csv(), g_error);
  for (size_t i = 0; i < g_count; ++i) {
    const ChordRule &row = g_rules[i];
    ChordRecipe got;
    char msg[160];
    snprintf(msg, sizeof(msg), "id %u output [%s]", static_cast<unsigned>(row.id), row.output);
    TEST_ASSERT_TRUE_MESSAGE(chord_parse_recipe(row.output, &got), msg);
    TEST_ASSERT_FALSE_MESSAGE(got.failed, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, static_cast<int>(got.skip_count), msg);
    if (row.output[0] != '\0') TEST_ASSERT_TRUE_MESSAGE(got.count > 0, msg);
  }
}

static void assert_fold(unsigned char ascii, uint8_t usage, bool shift) {
  const LayoutFold fold = layout_fold_ascii(&kLayoutJis, ascii);
  char msg[32];
  snprintf(msg, sizeof(msg), "fold %c", ascii);
  TEST_ASSERT_TRUE_MESSAGE(fold.present, msg);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(usage, fold.usage, msg);
  if (shift) TEST_ASSERT_TRUE_MESSAGE(fold.shift, msg);
  else TEST_ASSERT_FALSE_MESSAGE(fold.shift, msg);
}

static void assert_same_events(const HostLayout *layout, const char *recipe) {
  ChordRecipe parsed;
  TEST_ASSERT_TRUE_MESSAGE(chord_parse_recipe(recipe, &parsed), recipe);
  ChordEvent out[kChordRecipeCap];
  size_t count = 0;
  TEST_ASSERT_TRUE_MESSAGE(layout_apply(layout, parsed.events, parsed.count, out, kChordRecipeCap,
                                        &count),
                           recipe);
  TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(parsed.count), static_cast<int>(count), recipe);
  for (size_t i = 0; i < count; ++i) {
    char msg[48];
    snprintf(msg, sizeof(msg), "%s [%u]", recipe, static_cast<unsigned>(i));
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(parsed.events[i].op),
                                  static_cast<int>(out[i].op), msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(parsed.events[i].key),
                                  static_cast<int>(out[i].key), msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(parsed.events[i].code, out[i].code, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(parsed.events[i].gap_after_ms, out[i].gap_after_ms, msg);
  }
}

extern "C" void test_jis_layout_fold_and_identity(void) {
  assert_fold('a', 0x04, false);
  assert_fold('[', 0x30, false);
  assert_fold(']', 0x31, false);
  assert_fold('8', 0x25, false);
  assert_fold('(', 0x25, true);
  const LayoutPress yen = layout_resolve_press(&kLayoutJis, '\\');
  TEST_ASSERT_TRUE(yen.present);
  TEST_ASSERT_EQUAL_UINT8(0x89, yen.usage);
  TEST_ASSERT_EQUAL_UINT8(0, yen.modifiers);
  const LayoutPress under = layout_resolve_press(&kLayoutJis, '_');
  TEST_ASSERT_TRUE(under.present);
  TEST_ASSERT_EQUAL_UINT8(0x87, under.usage);
  TEST_ASSERT_EQUAL_UINT8(0x02, under.modifiers);
  const LayoutPress bar = layout_resolve_press(&kLayoutJis, '|');
  TEST_ASSERT_TRUE(bar.present);
  TEST_ASSERT_EQUAL_UINT8(0x89, bar.usage);
  TEST_ASSERT_EQUAL_UINT8(0x02, bar.modifiers);
  const LayoutPress missing = layout_resolve_press(&kLayoutJis, 0x7F);
  TEST_ASSERT_FALSE(missing.present);
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(kLayoutJis.usage_count));
  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(kLayoutJis.combo_count));
  assert_same_events(&kLayoutJis, "Shift+8");
  assert_same_events(&kLayoutJis, "Henkan");

  // A filled profile is not shipped. This only checks the rewrite tables are consulted.
  static const LayoutUsageRewrite usages[] = {{0x8A, 0x35}};
  static const LayoutComboRewrite combos[] = {{kLayoutModShift, '8', kLayoutModShift, '9'}};
  HostLayout alt = kLayoutJis;
  alt.name = "probe";
  alt.usages = usages;
  alt.usage_count = 1;
  alt.combos = combos;
  alt.combo_count = 1;

  ChordRecipe shift8;
  TEST_ASSERT_TRUE(chord_parse_recipe("Shift+8", &shift8));
  ChordEvent shifted[kChordRecipeCap];
  size_t shifted_count = 0;
  TEST_ASSERT_TRUE(
      layout_apply(&alt, shift8.events, shift8.count, shifted, kChordRecipeCap, &shifted_count));
  ChordRecipe shift9;
  TEST_ASSERT_TRUE(chord_parse_recipe("Shift+9", &shift9));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(shift9.count), static_cast<int>(shifted_count));
  for (size_t i = 0; i < shifted_count; ++i) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(shift9.events[i].op), static_cast<int>(shifted[i].op));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(shift9.events[i].key), static_cast<int>(shifted[i].key));
    TEST_ASSERT_EQUAL_INT(shift9.events[i].code, shifted[i].code);
    TEST_ASSERT_EQUAL_INT(shift9.events[i].gap_after_ms, shifted[i].gap_after_ms);
  }

  ChordRecipe henkan;
  TEST_ASSERT_TRUE(chord_parse_recipe("Henkan", &henkan));
  ChordEvent raw[kChordRecipeCap];
  size_t raw_count = 0;
  TEST_ASSERT_TRUE(
      layout_apply(&alt, henkan.events, henkan.count, raw, kChordRecipeCap, &raw_count));
  TEST_ASSERT_EQUAL_INT(2, static_cast<int>(raw_count));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordEvOp::Press), static_cast<int>(raw[0].op));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(ChordKeyKind::Raw), static_cast<int>(raw[0].key));
  TEST_ASSERT_EQUAL_INT(0x35, raw[0].code);
  TEST_ASSERT_EQUAL_INT(0x8A, henkan.events[0].code);
}

static void assert_applied_matches(const HostLayout *layout, const char *recipe,
                                   const char *expect_recipe) {
  ChordRecipe parsed;
  TEST_ASSERT_TRUE_MESSAGE(chord_parse_recipe(recipe, &parsed), recipe);
  ChordEvent out[kChordRecipeCap];
  size_t count = 0;
  TEST_ASSERT_TRUE_MESSAGE(layout_apply(layout, parsed.events, parsed.count, out, kChordRecipeCap,
                                        &count),
                           recipe);
  ChordRecipe expect;
  TEST_ASSERT_TRUE_MESSAGE(chord_parse_recipe(expect_recipe, &expect), expect_recipe);
  TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(expect.count), static_cast<int>(count), recipe);
  for (size_t i = 0; i < count; ++i) {
    char msg[64];
    snprintf(msg, sizeof(msg), "%s -> %s [%u]", recipe, expect_recipe, static_cast<unsigned>(i));
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(expect.events[i].op),
                                  static_cast<int>(out[i].op), msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(expect.events[i].key),
                                  static_cast<int>(out[i].key), msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(expect.events[i].code, out[i].code, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(expect.events[i].gap_after_ms, out[i].gap_after_ms, msg);
  }
}

extern "C" void test_us_layout_fold_and_shift_row(void) {
  const LayoutFold bracket = layout_fold_ascii(&kLayoutUs, '[');
  TEST_ASSERT_TRUE(bracket.present);
  TEST_ASSERT_EQUAL_UINT8(0x2f, bracket.usage);
  TEST_ASSERT_FALSE(bracket.shift);
  const LayoutFold close_bracket = layout_fold_ascii(&kLayoutUs, ']');
  TEST_ASSERT_TRUE(close_bracket.present);
  TEST_ASSERT_EQUAL_UINT8(0x30, close_bracket.usage);
  TEST_ASSERT_FALSE(close_bracket.shift);

  const unsigned char shared[] = {'a', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};
  for (unsigned char ascii : shared) {
    const LayoutFold us = layout_fold_ascii(&kLayoutUs, ascii);
    const LayoutFold jis = layout_fold_ascii(&kLayoutJis, ascii);
    char msg[32];
    snprintf(msg, sizeof(msg), "shared %c", ascii);
    TEST_ASSERT_TRUE_MESSAGE(us.present, msg);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(jis.usage, us.usage, msg);
    if (jis.shift) TEST_ASSERT_TRUE_MESSAGE(us.shift, msg);
    else TEST_ASSERT_FALSE_MESSAGE(us.shift, msg);
  }

  TEST_ASSERT_EQUAL_INT(0, static_cast<int>(kLayoutUs.usage_count));
  TEST_ASSERT_EQUAL_INT(2, static_cast<int>(kLayoutUs.combo_count));
  assert_applied_matches(&kLayoutUs, "Shift+8", "Shift+9");
  assert_applied_matches(&kLayoutUs, "Shift+9", "Shift+0");
  assert_same_events(&kLayoutUs, "Shift+1");
  assert_same_events(&kLayoutUs, "Shift+/");
  assert_same_events(&kLayoutUs, "[");
  assert_same_events(&kLayoutUs, "Henkan");
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_recipe_shapes);
  RUN_TEST(test_jis_layout_fold_and_identity);
  RUN_TEST(test_us_layout_fold_and_shift_row);
  RUN_TEST(test_skip_overflow_is_flagged);
  RUN_TEST(test_recipe_that_does_not_fit_fails);
  RUN_TEST(test_recipe_token_and_cap_bounds);
  RUN_TEST(test_shared_recipe_vectors);
  RUN_TEST(test_each_csv_output_parses);
  return UNITY_END();
}
