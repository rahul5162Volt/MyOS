#include "block.h"

#include "block_cache.h"
#include "kprintf.h"

static block_device_t* block_devices[BLOCK_MAX_DEVICES];
static uint32_t block_devices_used;

int block_register(block_device_t* device)
{
    if (block_devices_used == BLOCK_MAX_DEVICES)
    {
        return 0;
    }

    device->cached = 1;
    block_devices[block_devices_used++] = device;

    return 1;
}

uint32_t block_device_count(void)
{
    return block_devices_used;
}

block_device_t* block_get(uint32_t index)
{
    return index < block_devices_used ? block_devices[index] : 0;
}

static int block_range_valid(const block_device_t* device, uint32_t lba, uint32_t count)
{
    /* Written so that lba + count cannot wrap. */
    return device != 0 && lba < device->sector_count && count <= device->sector_count - lba;
}

static void block_report_retry(const block_device_t* device, uint32_t lba)
{
    kprintf("Disk %s: transfer at sector %u failed, trying again\n", device->name, (unsigned)lba);
}

int block_device_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    for (uint32_t attempt = 1; !device->read(device, lba, count, buffer); ++attempt)
    {
        if (attempt == BLOCK_ATTEMPTS)
        {
            return 0;
        }

        block_report_retry(device, lba);
    }

    return 1;
}

int block_device_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    for (uint32_t attempt = 1; !device->write(device, lba, count, buffer); ++attempt)
    {
        if (attempt == BLOCK_ATTEMPTS)
        {
            return 0;
        }

        block_report_retry(device, lba);
    }

    return 1;
}

int block_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    if (!block_range_valid(device, lba, count))
    {
        return 0;
    }

    return device->cached ? block_cache_read(device, lba, count, buffer)
                          : block_device_read(device, lba, count, buffer);
}

int block_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    if (!block_range_valid(device, lba, count))
    {
        return 0;
    }

    return device->cached ? block_cache_write(device, lba, count, buffer)
                          : block_device_write(device, lba, count, buffer);
}
