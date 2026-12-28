#ifndef BLOCK_H
#define BLOCK_H

/*
 * Block devices: disks seen as an array of 512-byte sectors, whatever
 * the hardware behind them. Filesystems use this, not a disk driver.
 */

#include <stdint.h>

#define BLOCK_SECTOR_SIZE 512
#define BLOCK_MAX_DEVICES 8

/* The longest a driver waits for a disk before it gives up on a try. */
#define BLOCK_WAIT_MS 10000
/* Tries before a transfer is reported as failed. */
#define BLOCK_ATTEMPTS 3

typedef struct block_device block_device_t;

struct block_device
{
    char name[8];
    uint32_t sector_count;
    /* Return 1 on success. The range has already been checked. */
    int (*read)(block_device_t* device, uint32_t lba, uint32_t count, void* buffer);
    int (*write)(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer);
    void* driver_data;
    int cached; /* kept by block_cache.h; set for registered devices */
};

/*
 * The device must stay valid for good, and is cached from here on. Returns
 * 0 if the table is full.
 */
int block_register(block_device_t* device);

uint32_t block_device_count(void);
block_device_t* block_get(uint32_t index); /* 0 if there is no such device */

/*
 * `buffer` holds count * BLOCK_SECTOR_SIZE bytes. Return 1 on success,
 * 0 if the range runs past the end of the device or the transfer fails.
 */
int block_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer);
int block_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer);

/*
 * One transfer by the driver, tried up to BLOCK_ATTEMPTS times. For the
 * block layer and its cache, which have checked the range.
 */
int block_device_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer);
int block_device_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer);

#endif
