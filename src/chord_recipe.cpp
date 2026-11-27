#include "chord_core.h"

#include <string.h>

static constexpr int kComboMaxMods = 4;
// Modifiers plus one key, plus one sentinel slot to detect too many parts.
static constexpr int kComboMaxParts = kComboMaxMods + 2;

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

  char *parts[kComboMaxParts];
  int n = 0;
  char *cursor = buf;
  while (n < kComboMaxParts) {
    parts[n++] = cursor;
    char *plus = strchr(cursor, '+');
    if (plus == nullptr) break;
    // "Shift++" keeps a final "+" as its own part.
    if (plus[1] == '\0') break;
    *plus = '\0';
    cursor = plus + 1;
  }
  const bool last_is_plus = cursor[0] == '+' && cursor[1] == '\0';
  if (n < 2 || (strchr(cursor, '+') != nullptr && !last_is_plus) || n - 1 > kComboMaxMods) {
    add_skip(out, token, len, false);
    return true;
  }

  ChordKeyKind mods[kComboMaxMods];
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
// so the caller keeps going.
static void take_token(ChordRecipe *out, const char *token, bool *abort_recipe) {
  *abort_recipe = false;
  const size_t room = kChordRecipeCap - out->count;

  ChordKeyKind named = ChordKeyKind::Char;
  uint8_t named_code = 0;
  if (named_key(token, &named, &named_code)) {
    if (room < 2) {
      *abort_recipe = true;
      return;
    }
    if (!put_event(out, ChordEvOp::Press, named, named_code, kChordTapGapMs) ||
        !put_event(out, ChordEvOp::ReleaseAll, ChordKeyKind::Char, 0, kChordTapGapMs)) {
      *abort_recipe = true;
      return;
    }
    return;
  }

  if (take_combo(out, token)) {
    if (out->failed) *abort_recipe = true;
    return;
  }

  const size_t len = strlen(token);
  // One Write per byte. HID turns each Write into press then release, and that
  // release already waits the Write's tap gap. A trailing ReleaseAll would be
  // a second release report. Named and combo tokens still end on ReleaseAll.
  if (len > room) {
    *abort_recipe = true;
    return;
  }
  for (size_t i = 0; i < len; ++i) {
    if (!is_plain_char(static_cast<unsigned char>(token[i]))) {
      add_skip(out, token, len, false);
      return;
    }
  }
  for (size_t i = 0; i < len; ++i) {
    if (!put_event(out, ChordEvOp::Write, ChordKeyKind::Char, static_cast<uint8_t>(token[i]),
                   kChordTapGapMs)) {
      *abort_recipe = true;
      return;
    }
  }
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
