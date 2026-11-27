#include "chord_core.h"

#include <string.h>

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
    const bool better = best < 0 || req_n > best_req || (req_n == best_req && opt_n < best_opt) ||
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
