#include "mem.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <stdlib.h>

void *mem_alloc(size_t bytes) {
  void *pointer = ps_malloc(bytes);
  if (pointer == nullptr) pointer = malloc(bytes);
  return pointer;
}

void mem_free(void *pointer) {
  if (pointer == nullptr) return;
  if (esp_ptr_external_ram(pointer)) heap_caps_free(pointer);
  else free(pointer);
}
