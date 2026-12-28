#include "kernel_test_boot.h"

#include <stdint.h>

#include "block.h"
#include "block_cache.h"
#include "boot_disk.h"
#include "boot_info.h"
#include "video_info.h"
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
             (block_cache_forget(disk), block_read(disk, last, 1, read)) &&
             memcmp(written, read, sizeof(read)) == 0;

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

/* Both loaders leave the same things in low memory. */
int test_boot_info(void)
{
    const video_info_t* video = (const video_info_t*)VIDEO_INFO_ADDRESS;
    uint32_t rsdp = boot_info_rsdp();
    uint32_t firmware = boot_info_firmware();

    int screen = video->width == 1024 && video->height == 768 && video->bpp == 32 &&
                 video->pitch >= 1024 * 4 && video->framebuffer != 0;

    /* Only UEFI has to name the ACPI tables. */
    return screen &&
           (firmware == BOOT_FIRMWARE_UEFI || (firmware == BOOT_FIRMWARE_BIOS && rsdp == 0));
}

/*
 * The UEFI loader reads the kernel from the volume's first data sector
 * (see boot/uefi.asm): it must be this kernel.
 */
int test_boot_kernel_file(void)
{
    static uint8_t sector[BLOCK_SECTOR_SIZE];
    block_device_t* disk = boot_disk_memory();

    return disk != 0 && block_read(disk, BOOT_DISK_KERNEL_SECTOR, 1, sector) &&
           memcmp(sector, PHYS_TO_VIRT(0x10000), sizeof(sector)) == 0;
}
