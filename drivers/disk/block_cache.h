#ifndef BLOCK_CACHE_H
#define BLOCK_CACHE_H

/*
 * Recently used sectors, kept in memory. The block layer sends devices
 * marked `cached` through here.
 *
 * Writes go to the device at once, as without a cache, so power off right
 * after a save loses nothing. Only reads are saved.
 */

#include "block.h"

/* Sectors held, and the longest transfer that is kept. */
#define BLOCK_CACHE_SECTORS      512
#define BLOCK_CACHE_TRANSFER_MAX 64

/* Takes its memory from the kernel heap. Without it nothing is cached. */
void block_cache_initialize(void);

/* As block_read and block_write, for a range already checked. */
int block_cache_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer);
int block_cache_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer);

/* Drops everything held for a device, so that the next reads reach it. */
void block_cache_forget(const block_device_t* device);

#endif
