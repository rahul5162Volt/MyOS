#ifndef MEMORY_REGION_H
#define MEMORY_REGION_H

#include <stdint.h>

void memory_mark_region_free(
    uint64_t base,
    uint64_t length
);

void memory_reserve_region(
    uint64_t base,
    uint64_t length
);

#endif
