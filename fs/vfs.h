#ifndef VFS_H
#define VFS_H

/*
 * The virtual filesystem: one tree of files that the rest of the
 * system opens by path, whatever filesystem is behind it. There is one
 * mounted volume, at "/", and it is read only for now.
 *
 * Every process has its own table of handles (vfs_files_t). Threads
 * may share one. Errors are the negative VFS_ERROR_* values.
 */

#include <stdint.h>

#include "block.h"
#include "sync/sync.h"
#include "vfs_abi.h"

/* A file or directory, as its filesystem identifies it. */
typedef struct
{
    uint32_t start; /* meaning is the filesystem's */
    uint32_t size;
    int directory;
} vfs_node_t;

/* What a filesystem provides. */
typedef struct
{
    /* Looks up an absolute path. Returns 1 if found. */
    int (*find)(const char* path, vfs_node_t* node);

    /* Bytes read, 0 at the end, -1 on an error. */
    int32_t (*read)(const vfs_node_t* node, uint32_t offset, void* buffer, uint32_t size);

    /* Bytes of memory an open directory needs for its position. */
    uint32_t cursor_size;

    /* Returns 1 if the listing could be started. */
    int (*dir_open)(const vfs_node_t* directory, void* cursor);

    /* 1 with the next entry, 0 at the end, -1 on an error. */
    int (*dir_next)(void* cursor, vfs_dir_entry_t* entry);
} vfs_filesystem_t;

typedef struct vfs_file vfs_file_t;

/* All zero is an empty table. */
typedef struct
{
    mutex_t lock;
    vfs_file_t* open[VFS_MAX_OPEN];
} vfs_files_t;

/*
 * Makes the volume on `device` the one at "/". Returns 0, and keeps
 * what was mounted, if no filesystem recognizes it. Nothing may be
 * open: handles do not survive a change of volume.
 */
int vfs_mount(block_device_t* device);

/* Mounts the first block device that holds a volume. Returns 1 if one did. */
int vfs_mount_first(void);

void vfs_unmount(void);

int vfs_stat(const char* path, vfs_stat_t* stat);

/* A handle (0 or more) on a file or directory. */
int vfs_open(vfs_files_t* files, const char* path);

/* Reads on from the handle's position. Returns the bytes read, 0 at the end. */
int32_t vfs_read(vfs_files_t* files, int handle, void* buffer, uint32_t size);

/* 1 with the next entry of an open directory, 0 at the end. */
int vfs_read_dir(vfs_files_t* files, int handle, vfs_dir_entry_t* entry);

/* 0, or VFS_ERROR_BAD_HANDLE. */
int vfs_close(vfs_files_t* files, int handle);

/* For a table no thread uses any more. */
void vfs_close_all(vfs_files_t* files);

#endif
