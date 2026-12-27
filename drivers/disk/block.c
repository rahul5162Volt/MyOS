#include "block.h"

static block_device_t* block_devices[BLOCK_MAX_DEVICES];
static uint32_t block_devices_used;

int block_register(block_device_t* device)
{
    if (block_devices_used == BLOCK_MAX_DEVICES)
    {
        return 0;
    }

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

int block_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    return block_range_valid(device, lba, count) && device->read(device, lba, count, buffer);
}

int block_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    return block_range_valid(device, lba, count) && device->write(device, lba, count, buffer);
}
