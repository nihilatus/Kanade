#include "chord_core.h"
#include "../support/chord_csv.h"

#include <stdio.h>
#include <string.h>

#include <unity.h>

static const ChordRule *rule_by_id(uint16_t id) {
  for (size_t i = 0; i < g_count; ++i) {
    if (g_rules[i].id == id) return &g_rules[i];
  }
  return nullptr;
}

// Spec oracle. Deliberately not chord_find_rule: larger required set, then
// tighter optional set, then smaller id.
static int spec_popcount(uint16_t value) {
  int n = 0;
  for (int bit = 0; bit < 16; ++bit) {
    if ((value & static_cast<uint16_t>(1u << bit)) != 0) ++n;
  }
  return n;
}

static int spec_find(uint16_t mask) {
  int best = -1;
  int best_req = -1;
  int best_opt = 1000;
  unsigned best_id = 100000;
  for (size_t i = 0; i < g_count; ++i) {
    const ChordRule &row = g_rules[i];
    const bool covers = (row.required & mask) == row.required;
    const uint16_t allowed = static_cast<uint16_t>(row.required | row.optional);
    const bool inside = (mask & static_cast<uint16_t>(~allowed)) == 0;
    if (!covers || !inside) continue;
    const int req_n = spec_popcount(row.required);
    const int opt_n = spec_popcount(row.optional);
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

static void check_mask(uint16_t src_id, uint16_t mask) {
  const int expected = spec_find(mask);
  const int got = chord_find_rule(g_rules, g_count, mask);
  char msg[180];
  snprintf(msg, sizeof(msg), "csv id %u mask 0x%04X core %d spec %d", static_cast<unsigned>(src_id),
           mask, got, expected);
  TEST_ASSERT_EQUAL_INT_MESSAGE(expected, got, msg);
  if (expected < 0) return;
  snprintf(msg, sizeof(msg), "csv id %u mask 0x%04X winner output", static_cast<unsigned>(src_id),
           mask);
  TEST_ASSERT_EQUAL_UINT16_MESSAGE(g_rules[expected].id, g_rules[got].id, msg);
  TEST_ASSERT_EQUAL_STRING_MESSAGE(g_rules[expected].output, g_rules[got].output, msg);
}

extern "C" void setUp(void) {}
extern "C" void tearDown(void) {}

extern "C" void test_key_order(void) {
  static const char *kOrder[] = {"LL", "LU", "LR", "LD", "LT0", "LT1", "LT2",
                                 "RL", "RU", "RR", "RD", "RT0", "RT1", "RT2"};
  TEST_ASSERT_EQUAL_INT(14, kChordKeyCount);
  for (int i = 0; i < kChordKeyCount; ++i) {
    TEST_ASSERT_EQUAL_STRING(kOrder[i], chord_key_name(i));
    TEST_ASSERT_EQUAL_INT(i, chord_key_index(kOrder[i]));
  }
  TEST_ASSERT_EQUAL_INT(-1, chord_key_index("nope"));
  TEST_ASSERT_NULL(chord_key_name(-1));
  TEST_ASSERT_NULL(chord_key_name(kChordKeyCount));
}

extern "C" void test_format_mask(void) {
  char buf[32];

  chord_format_mask(0, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("-", buf);

  chord_format_mask(static_cast<uint16_t>(1u << 0), buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("LL", buf);

  chord_format_mask(static_cast<uint16_t>((1u << 0) | (1u << 7)), buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("LL+RL", buf);

  char tiny[3];
  chord_format_mask(static_cast<uint16_t>((1u << 0) | (1u << 1)), tiny, sizeof(tiny));
  TEST_ASSERT_EQUAL_STRING("LL", tiny);
  TEST_ASSERT_EQUAL_INT('\0', tiny[2]);

  char one[1];
  one[0] = 'x';
  chord_format_mask(0, one, sizeof(one));
  TEST_ASSERT_EQUAL_INT('\0', one[0]);
}

extern "C" void test_csv_bits_match_firmware_table(void) {
  TEST_ASSERT_TRUE_MESSAGE(load_csv(), g_error);
  const ChordRule *n = rule_by_id(1);
  const ChordRule *tsu = rule_by_id(2);
  const ChordRule *backspace = rule_by_id(26);
  const ChordRule *ta = rule_by_id(50);
  const ChordRule *comma = rule_by_id(24);
  TEST_ASSERT_NOT_NULL(n);
  TEST_ASSERT_NOT_NULL(tsu);
  TEST_ASSERT_NOT_NULL(backspace);
  TEST_ASSERT_NOT_NULL(ta);
  TEST_ASSERT_NOT_NULL(comma);
  TEST_ASSERT_EQUAL_UINT16(0x0020, n->required);
  TEST_ASSERT_EQUAL_UINT16(0x0000, n->optional);
  TEST_ASSERT_EQUAL_STRING("nn", n->output);
  TEST_ASSERT_EQUAL_UINT16(0x1000, tsu->required);
  TEST_ASSERT_EQUAL_STRING("ltu", tsu->output);
  TEST_ASSERT_EQUAL_UINT16(0x0040, backspace->required);
  TEST_ASSERT_EQUAL_STRING("Backspace", backspace->output);
  TEST_ASSERT_EQUAL_UINT16(0x0008, ta->required);
  TEST_ASSERT_EQUAL_UINT16(0x0800, ta->optional);
  TEST_ASSERT_EQUAL_STRING("ta", ta->output);
  TEST_ASSERT_EQUAL_STRING(",", comma->output);
}

extern "C" void test_each_csv_row_matches_spec(void) {
  TEST_ASSERT_TRUE_MESSAGE(g_count > 0, g_error);
  TEST_ASSERT_EQUAL_INT(-1, chord_find_rule(nullptr, 1, 0x1));
  for (size_t i = 0; i < g_count; ++i) {
    const ChordRule &row = g_rules[i];
    check_mask(row.id, row.required);
    if (row.optional != 0) check_mask(row.id, static_cast<uint16_t>(row.required | row.optional));
  }
  const int empty = chord_find_rule(g_rules, g_count, 0);
  TEST_ASSERT_EQUAL_INT(-1, spec_find(0));
  TEST_ASSERT_EQUAL_INT(-1, empty);
  const uint16_t all = static_cast<uint16_t>((1u << kChordKeyCount) - 1);
  TEST_ASSERT_EQUAL_INT(spec_find(all), chord_find_rule(g_rules, g_count, all));
}

extern "C" void test_snapshot_keeps_largest_then_later(void) {
  ChordPeak peak;
  chord_peak_clear(&peak);
  chord_note_snapshot(&peak, 0x0001);
  TEST_ASSERT_EQUAL_UINT16(0x0001, peak.mask);
  TEST_ASSERT_EQUAL_UINT8(1, peak.count);
  chord_note_snapshot(&peak, 0x0001);
  TEST_ASSERT_EQUAL_UINT16(0x0001, peak.mask);
  chord_note_snapshot(&peak, 0x0002);
  TEST_ASSERT_EQUAL_UINT16(0x0002, peak.mask);
  TEST_ASSERT_EQUAL_UINT8(1, peak.count);
  chord_note_snapshot(&peak, 0x0003);
  TEST_ASSERT_EQUAL_UINT16(0x0003, peak.mask);
  TEST_ASSERT_EQUAL_UINT8(2, peak.count);
  chord_note_snapshot(&peak, 0x0001);
  TEST_ASSERT_EQUAL_UINT16(0x0003, peak.mask);
}

extern "C" void test_csv_repeat_comes_from_column(void) {
  TEST_ASSERT_TRUE_MESSAGE(load_csv(), g_error);
  const uint16_t allow_ids[] = {4, 5, 6, 7, 26};
  for (uint16_t id : allow_ids) {
    const ChordRule *row = rule_by_id(id);
    char msg[48];
    snprintf(msg, sizeof(msg), "id %u should allow repeat", static_cast<unsigned>(id));
    TEST_ASSERT_NOT_NULL_MESSAGE(row, msg);
    TEST_ASSERT_TRUE_MESSAGE(row->repeat, msg);
  }
  const ChordRule *nn = rule_by_id(1);
  TEST_ASSERT_NOT_NULL(nn);
  TEST_ASSERT_FALSE(nn->repeat);
  int allows = 0;
  for (size_t i = 0; i < g_count; ++i) {
    if (g_rules[i].repeat) ++allows;
  }
  TEST_ASSERT_EQUAL_INT(5, allows);
}

extern "C" void test_csv_user_edit_comes_from_column(void) {
  TEST_ASSERT_TRUE_MESSAGE(load_csv(), g_error);
  const uint16_t editable_ids[] = {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23};
  for (uint16_t id : editable_ids) {
    const ChordRule *row = rule_by_id(id);
    char msg[56];
    snprintf(msg, sizeof(msg), "id %u should be label_output", static_cast<unsigned>(id));
    TEST_ASSERT_NOT_NULL_MESSAGE(row, msg);
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(kChordUserEditLabelOutput, row->user_edit, msg);
  }
  const ChordRule *nn = rule_by_id(1);
  const ChordRule *open_quote = rule_by_id(8);
  const ChordRule *comma = rule_by_id(24);
  TEST_ASSERT_NOT_NULL(nn);
  TEST_ASSERT_NOT_NULL(open_quote);
  TEST_ASSERT_NOT_NULL(comma);
  TEST_ASSERT_EQUAL_UINT8(kChordUserEditNo, nn->user_edit);
  TEST_ASSERT_EQUAL_UINT8(kChordUserEditNo, open_quote->user_edit);
  TEST_ASSERT_EQUAL_UINT8(kChordUserEditNo, comma->user_edit);
  int editable = 0;
  for (size_t i = 0; i < g_count; ++i) {
    if (g_rules[i].user_edit == kChordUserEditLabelOutput) ++editable;
  }
  TEST_ASSERT_EQUAL_INT(14, editable);
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_key_order);
  RUN_TEST(test_format_mask);
  RUN_TEST(test_snapshot_keeps_largest_then_later);
  RUN_TEST(test_csv_bits_match_firmware_table);
  RUN_TEST(test_each_csv_row_matches_spec);
  RUN_TEST(test_csv_repeat_comes_from_column);
  RUN_TEST(test_csv_user_edit_comes_from_column);
  return UNITY_END();
}
