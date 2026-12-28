#ifndef VFS_FAT_H
#define VFS_FAT_H

/* FAT as a filesystem of the VFS. */

#include "vfs.h"

/* The FAT volume on `device`, or 0. There is room for one at a time. */
const vfs_filesystem_t* vfs_fat_mount(block_device_t* device);

#endif
