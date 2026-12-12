#include "kernel_test_memory.h"

#include <stdint.h>

#include "memory_map.h"
#include "vm_layout.h"

uint16_t kernel_test_get_memory_map_count(void)
{
    return *(const uint16_t*)PHYS_TO_VIRT(0xAFF0);
}

void kernel_test_get_memory_region(
    uint16_t index,
    memory_region_t* region
)
{
    const memory_region_t* memory_map =
        (const memory_region_t*)PHYS_TO_VIRT(0xA000);

    *region = memory_map[index];
}
