#ifndef MEMORY_H
#define MEMORY_H

#include <stdint.h>

#include "memory_map.h"

#define MEMORY_PAGE_SIZE 4096

#define MEMORY_MAX_PHYSICAL_ADDRESS 0xFFFFFFFFULL

/* Placeholder heap window (see kernel/memory/heap). */
#define MEMORY_HEAP_START 0x00100000
#define MEMORY_HEAP_SIZE  0x00100000

/*
 * Builds the physical page allocator from the BIOS E820 map.
 * Returns 0 if no place for the page bitmaps could be found.
 */
int memory_initialize(
    const memory_region_t* regions,
    uint32_t region_count
);

void* memory_allocate_page(void);
void memory_free_page(void* address);

int memory_is_page_available(void* address);

/* End (exclusive) of the highest usable RAM below 4 GiB. */
uint64_t memory_get_usable_end(void);

uint32_t memory_get_total_pages(void);
uint32_t memory_get_free_pages(void);

#endif
