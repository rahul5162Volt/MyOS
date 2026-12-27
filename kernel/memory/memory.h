#ifndef MEMORY_H
#define MEMORY_H

#include <stdint.h>

#include "memory_map.h"

#define MEMORY_PAGE_SIZE 4096

#define MEMORY_MAX_PHYSICAL_ADDRESS 0xFFFFFFFFULL

/*
 * Builds the physical page allocator from the BIOS E820 map.
 * Returns 0 if no place for the page bitmaps could be found.
 */
int memory_initialize(
    const memory_region_t* regions,
    uint32_t region_count
);

#define MEMORY_4GIB_LIMIT 0x100000000ULL

/*
 * Returns the physical address of a free 4 KiB page, or 0.
 * The kernel can only touch it after mapping it, or through the
 * direct map (PHYS_TO_VIRT) if it is below 768 MiB.
 */
void* memory_allocate_page(void);

/* Same, but the page lies entirely below `limit` (physical). */
void* memory_allocate_page_below(uint64_t limit);
void memory_free_page(void* address);

int memory_is_page_available(void* address);

/* End (exclusive) of the highest usable RAM below 4 GiB. */
uint64_t memory_get_usable_end(void);

uint32_t memory_get_total_pages(void);
uint32_t memory_get_free_pages(void);

#endif
