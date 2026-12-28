#include "memory_boot.h"
#include "memory.h"
#include "memory_region.h"
#include "boot_disk.h"
#include "vm_layout.h"

#define BOOT_MEMORY_MAP_ADDRESS       0x0000A000
#define BOOT_MEMORY_MAP_COUNT_ADDRESS 0x0000AFF0

int memory_initialize_from_bootloader(void)
{
    const memory_region_t* memory_map =
        (const memory_region_t*)PHYS_TO_VIRT(BOOT_MEMORY_MAP_ADDRESS);

    const uint32_t memory_map_count = *(const uint16_t*)PHYS_TO_VIRT(BOOT_MEMORY_MAP_COUNT_ADDRESS);

    if (!memory_initialize(memory_map, memory_map_count))
    {
        return 0;
    }

    /* Stage 2's copy of the boot volume. */
    memory_reserve_region(BOOT_DISK_MEMORY, BOOT_DISK_VOLUME_SECTORS * BLOCK_SECTOR_SIZE);

    return 1;
}
