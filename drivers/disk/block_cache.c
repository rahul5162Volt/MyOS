#include "block_cache.h"

#include <stdint.h>

#include "heap.h"
#include "kprintf.h"
#include "lib/string.h"
#include "sync/sync.h"

/* A sector can be in any of the ways of one set, picked by its number. */
#define CACHE_WAYS 4
#define CACHE_SETS (BLOCK_CACHE_SECTORS / CACHE_WAYS)

typedef struct
{
    const block_device_t* device; /* 0 when empty */
    uint32_t lba;
    uint32_t used; /* cache_clock at the last use */
} cache_line_t;

static cache_line_t cache_lines[BLOCK_CACHE_SECTORS];
static uint8_t* cache_data; /* one sector per line */
static uint32_t cache_clock;

/*
 * Held across the transfer too: a read must not put old data back after
 * a write to the same sector.
 */
static mutex_t cache_lock;

static uint8_t* cache_sector(const cache_line_t* line)
{
    return cache_data + (uint32_t)(line - cache_lines) * BLOCK_SECTOR_SIZE;
}

static cache_line_t* cache_set(uint32_t lba)
{
    return &cache_lines[(lba % CACHE_SETS) * CACHE_WAYS];
}

static cache_line_t* cache_find(const block_device_t* device, uint32_t lba)
{
    cache_line_t* set = cache_set(lba);

    for (uint32_t way = 0; way < CACHE_WAYS; ++way)
    {
        if (set[way].device == device && set[way].lba == lba)
        {
            return &set[way];
        }
    }

    return 0;
}

/* Keeps a sector, in place of the set's least recently used one if it is full. */
static void cache_store(const block_device_t* device, uint32_t lba, const uint8_t* data)
{
    cache_line_t* line = cache_find(device, lba);

    if (line == 0)
    {
        cache_line_t* set = cache_set(lba);

        line = set;

        for (uint32_t way = 1; line->device != 0 && way < CACHE_WAYS; ++way)
        {
            if (set[way].device == 0 || cache_clock - set[way].used > cache_clock - line->used)
            {
                line = &set[way];
            }
        }
    }

    /* Empty while it is copied: a thread killed here leaves no half sector. */
    line->device = 0;
    memcpy(cache_sector(line), data, BLOCK_SECTOR_SIZE);
    line->lba = lba;
    line->used = ++cache_clock;
    line->device = device;
}

/* Returns 1 if every sector was held, with all of them in `buffer`. */
static int cache_copy_out(const block_device_t* device, uint32_t lba, uint32_t count,
                          uint8_t* buffer)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        cache_line_t* line = cache_find(device, lba + i);

        if (line == 0)
        {
            return 0;
        }

        line->used = ++cache_clock;
        memcpy(buffer + i * BLOCK_SECTOR_SIZE, cache_sector(line), BLOCK_SECTOR_SIZE);
    }

    return 1;
}

static void cache_drop(const block_device_t* device, uint32_t lba, uint32_t count)
{
    for (uint32_t i = 0; i < BLOCK_CACHE_SECTORS; ++i)
    {
        /* The subtraction wraps for sectors before the range. */
        if (cache_lines[i].device == device && cache_lines[i].lba - lba < count)
        {
            cache_lines[i].device = 0;
        }
    }
}

void block_cache_initialize(void)
{
    cache_data = kmalloc(BLOCK_CACHE_SECTORS * BLOCK_SECTOR_SIZE);

    if (cache_data == 0)
    {
        kprintf("Disk cache: no memory, reading from the disks every time\n");
    }
}

int block_cache_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    /* Long transfers would push out everything else. The device is never behind. */
    if (cache_data == 0 || count > BLOCK_CACHE_TRANSFER_MAX)
    {
        return block_device_read(device, lba, count, buffer);
    }

    mutex_lock(&cache_lock);

    int ok = cache_copy_out(device, lba, count, buffer);

    if (!ok)
    {
        ok = block_device_read(device, lba, count, buffer);

        for (uint32_t i = 0; ok && i < count; ++i)
        {
            cache_store(device, lba + i, (const uint8_t*)buffer + i * BLOCK_SECTOR_SIZE);
        }
    }

    mutex_unlock(&cache_lock);

    return ok;
}

int block_cache_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    if (cache_data == 0)
    {
        return block_device_write(device, lba, count, buffer);
    }

    mutex_lock(&cache_lock);

    /* Dropped first: after a failed or cut off write, the disk's content is unknown. */
    cache_drop(device, lba, count);

    int ok = block_device_write(device, lba, count, buffer);

    for (uint32_t i = 0; ok && count <= BLOCK_CACHE_TRANSFER_MAX && i < count; ++i)
    {
        cache_store(device, lba + i, (const uint8_t*)buffer + i * BLOCK_SECTOR_SIZE);
    }

    mutex_unlock(&cache_lock);

    return ok;
}

void block_cache_forget(const block_device_t* device)
{
    mutex_lock(&cache_lock);
    cache_drop(device, 0, UINT32_MAX);
    mutex_unlock(&cache_lock);
}
