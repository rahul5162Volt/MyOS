#ifndef MEMORY_BITMAP_H
#define MEMORY_BITMAP_H

#include <stdint.h>

void memory_bitmap_initialize(void);

void memory_bitmap_mark_used(uint32_t page);
void memory_bitmap_mark_free(uint32_t page);

void memory_bitmap_mark_reserved(uint32_t page);

int memory_bitmap_is_used(uint32_t page);
int memory_bitmap_is_reserved(uint32_t page);

#endif
