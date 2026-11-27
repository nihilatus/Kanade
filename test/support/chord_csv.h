#pragma once

#include "chord_core.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ChordRule g_rules[256];
static char g_pool[64 * 1024];
static size_t g_pool_used = 0;
static size_t g_count = 0;
static char g_error[240];

inline void set_error(const char *msg) { snprintf(g_error, sizeof(g_error), "%s", msg); }

inline bool pool_add(const char *src, const char **out) {
  const size_t n = strlen(src);
  if (g_pool_used + n + 1 > sizeof(g_pool)) return false;
  char *dest = g_pool + g_pool_used;
  memcpy(dest, src, n + 1);
  g_pool_used += n + 1;
  *out = dest;
  return true;
}

inline bool mask_of(const char *field, uint16_t *mask) {
  *mask = 0;
  if (field[0] == '\0') return true;
  const char *p = field;
  while (*p != '\0') {
    char name[8];
    size_t n = 0;
    while (*p != '\0' && *p != '+') {
      if (n + 1 >= sizeof(name)) return false;
      name[n++] = *p++;
    }
    name[n] = '\0';
    if (*p == '+') ++p;
    if (name[0] == '\0') return false;
    const int index = chord_key_index(name);
    if (index < 0) return false;
    const uint16_t bit = static_cast<uint16_t>(1u << index);
    if ((*mask & bit) != 0) return false;
    *mask = static_cast<uint16_t>(*mask | bit);
  }
  return true;
}

inline bool read_field(const char **pp, char *dest, size_t cap) {
  const char *p = *pp;
  size_t n = 0;
  if (*p == '"') {
    ++p;
    while (*p != '\0') {
      if (*p == '"') {
        if (p[1] == '"') {
          if (n + 1 >= cap) return false;
          dest[n++] = '"';
          p += 2;
          continue;
        }
        ++p;
        break;
      }
      if (n + 1 >= cap) return false;
      dest[n++] = *p++;
    }
  } else {
    while (*p != '\0' && *p != ',' && *p != '\n' && *p != '\r') {
      if (n + 1 >= cap) return false;
      dest[n++] = *p++;
    }
  }
  dest[n] = '\0';
  *pp = p;
  return true;
}

inline bool load_csv() {
  g_count = 0;
  g_pool_used = 0;
  g_error[0] = '\0';

  static const char *kPaths[] = {
      "data/chord_map.machine.csv",
      "../data/chord_map.machine.csv",
      "../../data/chord_map.machine.csv",
      "../../../data/chord_map.machine.csv",
  };
  FILE *file = nullptr;
  for (const char *path : kPaths) {
    file = fopen(path, "rb");
    if (file != nullptr) break;
  }
  if (file == nullptr) {
    set_error("could not open data/chord_map.machine.csv");
    return false;
  }
  if (fseek(file, 0, SEEK_END) != 0) {
    fclose(file);
    set_error("could not read chord map");
    return false;
  }
  const long bytes = ftell(file);
  if (bytes < 0 || bytes > 512 * 1024) {
    fclose(file);
    set_error("chord map has an unexpected size");
    return false;
  }
  if (fseek(file, 0, SEEK_SET) != 0) {
    fclose(file);
    set_error("could not read chord map");
    return false;
  }
  char *text = static_cast<char *>(malloc(static_cast<size_t>(bytes) + 1));
  if (text == nullptr) {
    fclose(file);
    set_error("out of memory");
    return false;
  }
  const size_t got = fread(text, 1, static_cast<size_t>(bytes), file);
  fclose(file);
  text[got] = '\0';

  const char *p = text;
  if (got >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
      static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
    p += 3;
  }

  bool header_seen = false;
  while (*p != '\0') {
    char fields[8][160];
    int nfields = 0;
    while (nfields < 8 && *p != '\0' && *p != '\n' && *p != '\r') {
      if (!read_field(&p, fields[nfields], sizeof(fields[nfields]))) {
        free(text);
        set_error("a csv field is too long");
        return false;
      }
      ++nfields;
      if (*p == ',') ++p;
    }
    if (*p == '\r') ++p;
    if (*p == '\n') ++p;
    if (nfields == 0) continue;
    if (!header_seen && strcmp(fields[0], "id") == 0) {
      header_seen = true;
      continue;
    }
    if (fields[0][0] == '\0') continue;
    if (nfields < 7) {
      free(text);
      set_error("a csv row is missing columns");
      return false;
    }
    if (g_count >= sizeof(g_rules) / sizeof(g_rules[0])) {
      free(text);
      set_error("too many csv rows");
      return false;
    }
    char *end = nullptr;
    const long id = strtol(fields[0], &end, 10);
    if (end == fields[0] || *end != '\0' || id < 1 || id > 65535) {
      free(text);
      snprintf(g_error, sizeof(g_error), "bad id [%s]", fields[0]);
      return false;
    }
    uint16_t required = 0;
    uint16_t optional = 0;
    const char *optional_field = nfields >= 5 ? fields[4] : "";
    if (!mask_of(fields[3], &required) || !mask_of(optional_field, &optional)) {
      free(text);
      snprintf(g_error, sizeof(g_error), "bad keys on id %ld", id);
      return false;
    }
    const char *kana = "";
    const char *output = "";
    if (!pool_add(fields[1], &kana) || !pool_add(fields[2], &output)) {
      free(text);
      set_error("string pool full");
      return false;
    }
    if (strcmp(fields[6], "allow") != 0 && strcmp(fields[6], "no") != 0) {
      free(text);
      snprintf(g_error, sizeof(g_error), "bad repeat on id %ld", id);
      return false;
    }
    ChordUserEdit user_edit = kChordUserEditNo;
    if (nfields >= 8) {
      if (strcmp(fields[7], "no") == 0) {
        user_edit = kChordUserEditNo;
      } else if (strcmp(fields[7], "label_output") == 0) {
        user_edit = kChordUserEditLabelOutput;
      } else {
        free(text);
        snprintf(g_error, sizeof(g_error), "bad user_edit on id %ld", id);
        return false;
      }
    }
    ChordRule &row = g_rules[g_count++];
    row.id = static_cast<uint16_t>(id);
    row.required = required;
    row.optional = optional;
    row.kana = kana;
    row.output = output;
    row.repeat = strcmp(fields[6], "allow") == 0;
    row.user_edit = user_edit;
  }
  free(text);
  if (!header_seen || g_count == 0) {
    set_error("chord map has no rows");
    return false;
  }
  return true;
}
