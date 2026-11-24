#pragma once

#include <stddef.h>
#include <stdint.h>

// LittleFS owner for /chords.json, the temp file, and the backup.
// chords.cpp does not rename or remove those paths.

// Writes data over the live file, then calls commit. Commit failure restores
// the previous live bytes. False leaves the previous bytes in place when the
// rollback rename works.
bool chord_store_install(const uint8_t *data, size_t len, bool (*commit)(void *ctx), void *ctx);

// The POST path: the scan core commits later. These are the two halves of
// chord_store_install. drop_bak runs only after that commit returns true.
bool chord_store_replace(const uint8_t *data, size_t len);
bool chord_store_restore();
bool chord_store_drop_bak();

// Deletes bak, tmp, and live. A false result leaves whatever remove failed on.
bool chord_store_erase();

// After the live table has accepted the bytes already in path, rename path
// onto the live name when that name is absent. Does nothing when path is
// already the live name. False leaves path where it was.
bool chord_store_adopt(const char *path);

bool chord_store_exists(const char *path);

enum class ChordStoreRead : uint8_t { Ok, Missing, TooLarge, NoMemory, Short };

// On Ok, *out is a mem_alloc buffer of *out_len bytes plus a trailing NUL.
// The caller frees it with mem_free. Every other result leaves *out null.
ChordStoreRead chord_store_read(const char *path, char **out, size_t *out_len);
