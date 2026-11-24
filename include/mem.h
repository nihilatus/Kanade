#pragma once

#include <stddef.h>

// General heap for HTTP bodies and the chord table. Not the chord-rule pool's
// private free. PSRAM first, then internal RAM. mem_free matches either.
void *mem_alloc(size_t bytes);
void mem_free(void *pointer);
