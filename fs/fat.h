#ifndef FAT_H
#define FAT_H

/*
 * Read-only FAT12, FAT16 and FAT32 with long file names, on a whole
 * disk or on the first FAT partition of one.
 *
 * Nothing is cached between calls, so threads may share a volume.
 * Names are ASCII; other characters read as '?'.
 */

#include <stdint.h>

#include "block.h"

#define FAT_NAME_MAX       255
#define FAT_SHORT_NAME_MAX 12 /* 8 + '.' + 3 */

typedef struct
{
    block_device_t* device;
    uint32_t type; /* 12, 16 or 32 */
    uint32_t sectors_per_cluster;
    uint32_t cluster_count;
    uint32_t fat_lba;
    uint32_t data_lba;
    uint32_t root_lba;     /* FAT12 and FAT16: the fixed root directory */
    uint32_t root_sectors; /* 0 on FAT32 */
    uint32_t root_cluster; /* FAT32 only */
} fat_volume_t;

/* A file or directory. */
typedef struct
{
    char name[FAT_NAME_MAX + 1];
    char short_name[FAT_SHORT_NAME_MAX + 1];
    uint32_t size;          /* 0 for a directory */
    uint32_t first_cluster; /* 0 for an empty file or a fixed root directory */
    int directory;
} fat_entry_t;

/* One sector kept while walking a table or a directory. */
typedef struct
{
    uint32_t lba;
    int valid;
    uint8_t data[BLOCK_SECTOR_SIZE];
} fat_sector_t;

/* Position in a directory listing. */
typedef struct
{
    const fat_volume_t* volume;
    uint32_t cluster; /* 0 in a fixed root directory */
    uint32_t clusters_seen;
    uint32_t index; /* next entry within the cluster or the fixed root */
    int finished;
    fat_sector_t sector;
} fat_dir_t;

/* Returns 1 if the device holds a FAT volume. */
int fat_mount(fat_volume_t* volume, block_device_t* device);

/*
 * Looks up a path such as "/docs/read me.txt", ignoring case. "/" is the
 * root directory; "." and ".." are not supported. Returns 1 if found.
 */
int fat_find(const fat_volume_t* volume, const char* path, fat_entry_t* entry);

/*
 * Reads up to `size` bytes from `offset`. Returns the number of bytes
 * read (0 at the end of the file), or -1 for a directory, a disk error
 * or a damaged volume.
 */
int32_t fat_read(const fat_volume_t* volume, const fat_entry_t* file, uint32_t offset, void* buffer,
                 uint32_t size);

/* Starts a listing. Returns 0 if the entry is not a directory. */
int fat_dir_open(const fat_volume_t* volume, const fat_entry_t* directory, fat_dir_t* dir);

/* Returns 1 with the next entry, 0 at the end, -1 on a damaged volume or disk error. */
int fat_dir_next(fat_dir_t* dir, fat_entry_t* entry);

#endif
