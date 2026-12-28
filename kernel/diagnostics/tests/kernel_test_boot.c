#include "kernel_test_boot.h"

#include <stdint.h>

#include "block.h"
#include "boot_disk.h"
#include "kernel_test_disk.h"
#include "lib/string.h"
#include "memory/memory_bitmap.h"
#include "memory/memory.h"

/* Stage 2's copy is there, kept from the allocator, and writable. */
int test_boot_memory(void)
{
    static uint8_t saved[BLOCK_SECTOR_SIZE];
    static uint8_t written[BLOCK_SECTOR_SIZE];
    static uint8_t read[BLOCK_SECTOR_SIZE];
    block_device_t* disk = boot_disk_memory();

    if (disk == 0 || disk->sector_count != BOOT_DISK_VOLUME_SECTORS ||
        !boot_disk_is_volume(disk, 0))
    {
        return 0;
    }

    uint32_t first = BOOT_DISK_MEMORY / MEMORY_PAGE_SIZE;
    uint32_t end =
        (BOOT_DISK_MEMORY + disk->sector_count * BLOCK_SECTOR_SIZE - 1) / MEMORY_PAGE_SIZE + 1;

    for (uint32_t page = first; page < end; ++page)
    {
        if (!memory_bitmap_is_used(page))
        {
            return 0;
        }
    }

    uint32_t last = disk->sector_count - 1;

    memset(written, 0x5A, sizeof(written));

    int ok = block_read(disk, last, 1, saved) && block_write(disk, last, 1, written) &&
             block_read(disk, last, 1, read) && memcmp(written, read, sizeof(read)) == 0;

    return block_write(disk, last, 1, saved) && ok;
}

/* Only a MyOS volume is taken for the boot disk. */
int test_boot_disk_choice(void)
{
    block_device_t* found = boot_disk_find();
    block_device_t* scratch = test_scratch_disk();

    return found != 0 && found != scratch &&
           !boot_disk_is_volume(test_blank_disk(), BOOT_DISK_VOLUME_START) &&
           (scratch == 0 || !boot_disk_is_volume(scratch, BOOT_DISK_VOLUME_START));
}
