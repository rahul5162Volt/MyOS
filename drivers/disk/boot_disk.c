#include "boot_disk.h"

#include <stdint.h>

#include "kprintf.h"
#include "lib/string.h"
#include "memory/vm_layout.h"

/* Where a FAT12 boot sector keeps the volume's serial number. */
#define SERIAL_OFFSET 39
#define MYOS_SERIAL   "SOYM" /* 0x4D594F53, see boot/boot_volume.inc */

#define COMPARE_SECTORS 8

static block_device_t memory_disk;
static block_device_t* found;

static uint8_t* memory_sector(uint32_t lba)
{
    return (uint8_t*)PHYS_TO_VIRT(BOOT_DISK_MEMORY) + lba * BLOCK_SECTOR_SIZE;
}

static int memory_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    (void)device;
    memcpy(buffer, memory_sector(lba), count * BLOCK_SECTOR_SIZE);

    return 1;
}

static int memory_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    (void)device;
    memcpy(memory_sector(lba), buffer, count * BLOCK_SECTOR_SIZE);

    return 1;
}

block_device_t* boot_disk_memory(void)
{
    return memory_disk.sector_count != 0 ? &memory_disk : 0;
}

int boot_disk_is_volume(block_device_t* device, uint32_t lba)
{
    static uint8_t sector[BLOCK_SECTOR_SIZE];

    return block_read(device, lba, 1, sector) &&
           memcmp(sector + SERIAL_OFFSET, MYOS_SERIAL, sizeof(MYOS_SERIAL) - 1) == 0;
}

/*
 * Whether the disk holds what stage 2 copied: another MyOS disk in the
 * PC, such as an old install, must not be taken for the boot disk.
 */
static int matches_memory(block_device_t* disk)
{
    static uint8_t sectors[COMPARE_SECTORS * BLOCK_SECTOR_SIZE];

    if (boot_disk_memory() == 0)
    {
        return 1;
    }

    for (uint32_t lba = 0; lba < BOOT_DISK_VOLUME_SECTORS; lba += COMPARE_SECTORS)
    {
        if (!block_read(disk, BOOT_DISK_VOLUME_START + lba, COMPARE_SECTORS, sectors) ||
            memcmp(sectors, memory_sector(lba), sizeof(sectors)) != 0)
        {
            return 0;
        }
    }

    return 1;
}

block_device_t* boot_disk_find(void)
{
    return found;
}

void boot_disk_initialize(void)
{
    uint32_t disks = block_device_count();
    uint32_t sectors = *(const uint32_t*)PHYS_TO_VIRT(BOOT_DISK_INFO_ADDRESS);

    if (sectors == BOOT_DISK_VOLUME_SECTORS)
    {
        memory_disk = (block_device_t){"ram0", sectors, memory_read, memory_write, 0, 0};
        block_register(&memory_disk);
        memory_disk.cached = 0; /* it is in memory already */
    }

    for (uint32_t i = 0; found == 0 && i < disks; ++i)
    {
        block_device_t* disk = block_get(i);

        if (boot_disk_is_volume(disk, BOOT_DISK_VOLUME_START) && matches_memory(disk))
        {
            found = disk;
        }
    }

    if (found != 0)
    {
        kprintf("Boot disk: %s\n", found->name);
    }
    else if (boot_disk_memory() != 0 && boot_disk_is_volume(&memory_disk, 0))
    {
        found = &memory_disk;
        kprintf("Boot disk: no driver for it, using the copy in RAM; "
                "saved files are lost at power off\n");
    }
    else
    {
        kprintf("Boot disk: not found\n");
    }
}
