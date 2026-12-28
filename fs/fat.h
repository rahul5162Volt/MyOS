#ifndef FAT_H
#define FAT_H

/*
 * FAT12, FAT16 and FAT32 with long file names, on a whole disk or on
 * the first FAT partition of one. Files can be created, appended to,
 * renamed, moved and deleted. Directories can be made and renamed, but
 * not moved or removed.
 *
 * Nothing but a hint for the next free cluster is cached between calls.
 * Threads may read a volume together, but a write needs the volume to
 * itself. Names are ASCII; other characters read as '?'.
 */

#include <stdint.h>

#include "block.h"

#define FAT_NAME_MAX       255
#define FAT_SHORT_NAME_MAX 12  /* 8 + '.' + 3 */
#define FAT_PATH_MAX       256 /* for the calls that change the volume */

/* Results of the calls that change the volume. */
#define FAT_ERROR_IO          (-1) /* disk error or damaged volume */
#define FAT_ERROR_NOT_FOUND   (-2) /* no such file, or no such directory to put it in */
#define FAT_ERROR_BAD_NAME    (-3)
#define FAT_ERROR_NOT_ALLOWED (-4) /* a directory or a read-only file */
#define FAT_ERROR_NO_SPACE    (-5) /* volume or root directory full */
#define FAT_ERROR_EXISTS      (-6) /* the new name is taken */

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
    uint32_t fat_sectors;  /* size of one table */
    uint32_t fat_copies;   /* tables kept alike, from fat_lba on */
    uint32_t info_lba;     /* FAT32 free space hints, 0 if none */
    uint32_t next_free;    /* where the search for a free cluster starts */
} fat_volume_t;

/* A file or directory. */
typedef struct
{
    char name[FAT_NAME_MAX + 1];
    char short_name[FAT_SHORT_NAME_MAX + 1];
    uint32_t size;          /* 0 for a directory */
    uint32_t first_cluster; /* 0 for an empty file or a fixed root directory */
    int directory;
    int read_only;
    uint32_t entry_lba;    /* the directory entry: its sector, 0 for the root, */
    uint32_t entry_offset; /* and its place in that sector */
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

/* Makes an empty file, or empties the one there. Returns 0 or a FAT_ERROR_*. */
int fat_create(fat_volume_t* volume, const char* path, fat_entry_t* entry);

/*
 * Adds to the end of a file and updates `file`. Returns the bytes
 * written, fewer than `size` if the volume fills up, or a FAT_ERROR_*.
 */
int32_t fat_append(fat_volume_t* volume, fat_entry_t* file, const void* buffer, uint32_t size);

/* Removes a file. Returns 0 or a FAT_ERROR_*. */
int fat_delete(fat_volume_t* volume, const char* path);

/* Makes an empty directory. Returns 0 or a FAT_ERROR_*. */
int fat_mkdir(fat_volume_t* volume, const char* path);

/*
 * Gives a file or directory the path `to`, which nothing else may have.
 * Only files can go to another directory. Returns 0 or a FAT_ERROR_*.
 */
int fat_rename(fat_volume_t* volume, const char* from, const char* to);

#endif
