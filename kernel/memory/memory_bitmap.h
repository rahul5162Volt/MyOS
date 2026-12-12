#ifndef MEMORY_BITMAP_H
#define MEMORY_BITMAP_H

#include <stdint.h>

/*
 * Two bitmaps, one bit per 4 KiB physical page:
 *   used     - page is allocated or not RAM
 *   reserved - page may never be allocated or freed
 *
 * The storage is provided by memory_initialize(), sized to the RAM
 * the BIOS reported, instead of covering all 4 GiB from .bss.
 */

/* Bytes of storage needed for both bitmaps covering page_count pages. */
uint32_t memory_bitmap_storage_size(uint32_t page_count);

/* Marks every page used and none reserved. */
void memory_bitmap_initialize(void* storage, uint32_t page_count);

uint32_t memory_bitmap_page_count(void);

void memory_bitmap_mark_used(uint32_t page);
void memory_bitmap_mark_free(uint32_t page);

void memory_bitmap_mark_reserved(uint32_t page);

/* Pages beyond page_count report used and reserved. */
int memory_bitmap_is_used(uint32_t page);
int memory_bitmap_is_reserved(uint32_t page);

#endif
