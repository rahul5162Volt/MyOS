#ifndef MEMORY_H
#define MEMORY_H

#include <stdint.h>

#include "memory_map.h"

#define MEMORY_PAGE_SIZE 4096

#define MEMORY_MAX_PHYSICAL_ADDRESS 0xFFFFFFFFULL
#define MEMORY_MAX_PAGES 1048576
#define MEMORY_BITMAP_SIZE (MEMORY_MAX_PAGES / 8)

void memory_initialize(
    const memory_region_t* regions,
    uint32_t region_count
);

void* memory_allocate_page(void);
void memory_free_page(void* address);

int memory_is_page_available(void* address);

#endif
