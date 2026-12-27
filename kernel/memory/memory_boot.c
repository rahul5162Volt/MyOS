#include "memory_boot.h"
#include "memory.h"
#include "vm_layout.h"

#define BOOT_MEMORY_MAP_ADDRESS       0x0000A000
#define BOOT_MEMORY_MAP_COUNT_ADDRESS 0x0000AFF0

int memory_initialize_from_bootloader(void)
{
    const memory_region_t* memory_map =
        (const memory_region_t*)PHYS_TO_VIRT(BOOT_MEMORY_MAP_ADDRESS);

    const uint32_t memory_map_count =
        *(const uint16_t*)PHYS_TO_VIRT(BOOT_MEMORY_MAP_COUNT_ADDRESS);

    return memory_initialize(
        memory_map,
        memory_map_count
    );
}
