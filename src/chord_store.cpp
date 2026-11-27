#include "chord_store.h"

#include <string.h>

#include <FS.h>
#include <LittleFS.h>

#undef write
#undef read
#undef send
#undef recv

#include "chords.h"
#include "config_files.h"
#include "mem.h"
#include "settings.h"

static bool lfs_exists(void *, const char *path) { return LittleFS.exists(path); }

static bool lfs_remove(void *, const char *path) { return LittleFS.remove(path); }

static bool lfs_rename(void *, const char *from, const char *to) {
  return LittleFS.rename(from, to);
}

static bool lfs_write(void *, const char *path, const uint8_t *data, size_t len) {
  File file = LittleFS.open(path, "w");
  if (!file) return false;
  const size_t wrote = file.write(data, len);
  file.flush();
  file.close();
  return wrote == len;
}

static ChordFileOps lfs_ops() {
  return ChordFileOps{nullptr, lfs_exists, lfs_remove, lfs_rename, lfs_write};
}

static bool remove_present(const char *path) {
  if (!LittleFS.exists(path)) return true;
  return LittleFS.remove(path);
}

bool chord_store_install(const uint8_t *data, size_t len, bool (*commit)(void *ctx), void *ctx) {
  const ChordFileOps ops = lfs_ops();
  return chord_files_install(&ops, data, len, kChordsPath, kChordsTmpPath, kChordsBakPath, commit,
                             ctx);
}

bool chord_store_replace(const uint8_t *data, size_t len) {
  const ChordFileOps ops = lfs_ops();
  return chord_files_replace(&ops, data, len, kChordsPath, kChordsTmpPath, kChordsBakPath);
}

bool chord_store_restore() {
  const ChordFileOps ops = lfs_ops();
  return chord_files_restore(&ops, kChordsPath, kChordsBakPath);
}

bool chord_store_drop_bak() { return remove_present(kChordsBakPath); }

bool chord_store_erase() {
  return remove_present(kChordsBakPath) && remove_present(kChordsTmpPath) &&
         remove_present(kChordsPath);
}

bool chord_store_exists(const char *path) {
  if (path == nullptr) return false;
  return LittleFS.exists(path);
}

ChordStoreRead chord_store_read(const char *path, char **out, size_t *out_len) {
  if (out != nullptr) *out = nullptr;
  if (out_len != nullptr) *out_len = 0;
  if (path == nullptr || out == nullptr || out_len == nullptr) return ChordStoreRead::Missing;
  File file = LittleFS.open(path, "r");
  if (!file) return ChordStoreRead::Missing;
  const size_t n = file.size();
  if (n == 0 || n > kChordsJsonMax) {
    file.close();
    return ChordStoreRead::TooLarge;
  }
  char *buf = static_cast<char *>(mem_alloc(n + 1));
  if (buf == nullptr) {
    file.close();
    return ChordStoreRead::NoMemory;
  }
  const size_t got = file.read(reinterpret_cast<uint8_t *>(buf), n);
  file.close();
  if (got != n) {
    mem_free(buf);
    return ChordStoreRead::Short;
  }
  buf[got] = '\0';
  *out = buf;
  *out_len = got;
  return ChordStoreRead::Ok;
}

bool chord_store_adopt(const char *path) {
  if (path == nullptr) return false;
  if (strcmp(path, kChordsPath) == 0) return true;
  if (LittleFS.exists(kChordsPath)) return false;
  return LittleFS.rename(path, kChordsPath);
}
