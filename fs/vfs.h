#ifndef VFS_H
#define VFS_H

/*
 * The virtual filesystem: one tree of files that the rest of the
 * system opens by path, whatever filesystem is behind it. There is one
 * mounted volume, at "/".
 *
 * Every process has its own table of handles (vfs_files_t). Threads
 * may share one. Only a handle from vfs_create writes, and a file that
 * is open can't be created again, deleted or renamed. Errors are the negative
 * VFS_ERROR_* values.
 */

#include <stdint.h>

#include "block.h"
#include "vfs_abi.h"

/* A file or directory, as its filesystem identifies it. */
typedef struct
{
    uint32_t start; /* meaning is the filesystem's */
    uint32_t size;
    int directory;
    uint32_t entry_sector; /* where the filesystem records the file; */
    uint32_t entry_offset; /* the same for two nodes of one file */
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

    /* Makes an empty file, or empties one. 0 or a VFS_ERROR_*. */
    int (*create)(const char* path, vfs_node_t* node);

    /* Adds to the end of a file. Bytes written, or a VFS_ERROR_*. */
    int32_t (*append)(vfs_node_t* node, const void* buffer, uint32_t size);

    /* Deletes a file. 0 or a VFS_ERROR_*. */
    int (*remove)(const char* path);

    /* Makes an empty directory. 0 or a VFS_ERROR_*. */
    int (*mkdir)(const char* path);

    /* Changes the path of a file or directory. 0 or a VFS_ERROR_*. */
    int (*rename)(const char* from, const char* to);
} vfs_filesystem_t;

typedef struct vfs_file vfs_file_t;

/* All zero is an empty table. */
typedef struct
{
    vfs_file_t* open[VFS_MAX_OPEN];
} vfs_files_t;

/*
 * Makes the volume on `device` the one at "/". Returns 0, and keeps
 * what was mounted, if no filesystem recognizes it. Nothing may be
 * open: handles do not survive a change of volume.
 */
int vfs_mount(block_device_t* device);

/* Mounts the boot disk's volume (boot_disk.h). Returns 1 if it could. */
int vfs_mount_boot(void);

void vfs_unmount(void);

int vfs_stat(const char* path, vfs_stat_t* stat);

/* A handle (0 or more) on a file or directory. */
int vfs_open(vfs_files_t* files, const char* path);

/* A handle for writing a new file, or an existing one from empty. */
int vfs_create(vfs_files_t* files, const char* path);

/*
 * Adds to the end of a file from vfs_create. Returns the bytes written,
 * fewer than `size` if the disk fills up.
 */
int32_t vfs_write(vfs_files_t* files, int handle, const void* buffer, uint32_t size);

/* Removes a file; directories can't be removed. */
int vfs_delete(const char* path);

/* Makes an empty directory in an existing one. */
int vfs_mkdir(const char* path);

/*
 * Renames, or moves a file. `to` is the whole new path and may not
 * exist, except as `from` in other letter case. A directory stays in
 * its parent.
 */
int vfs_rename(const char* from, const char* to);

/* Reads on from the handle's position. Returns the bytes read, 0 at the end. */
int32_t vfs_read(vfs_files_t* files, int handle, void* buffer, uint32_t size);

/* 1 with the next entry of an open directory, 0 at the end. */
int vfs_read_dir(vfs_files_t* files, int handle, vfs_dir_entry_t* entry);

/* 0, or VFS_ERROR_BAD_HANDLE. */
int vfs_close(vfs_files_t* files, int handle);

/* For a table no thread uses any more. */
void vfs_close_all(vfs_files_t* files);

#endif
