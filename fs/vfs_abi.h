#ifndef VFS_ABI_H
#define VFS_ABI_H

/* What file calls hand to programs: results, errors and limits. */

#include <stdint.h>

#define VFS_NAME_MAX 255
#define VFS_PATH_MAX 256 /* bytes, the closing 0 included */
#define VFS_MAX_OPEN 16  /* open files and directories per process */

/* -1 is taken: SYSCALL_ERROR_UNKNOWN_CALL. */
#define VFS_ERROR_NOT_FOUND     (-2)
#define VFS_ERROR_BAD_HANDLE    (-3)
#define VFS_ERROR_TOO_MANY_OPEN (-4)
#define VFS_ERROR_IS_DIRECTORY  (-5)
#define VFS_ERROR_NOT_DIRECTORY (-6)
#define VFS_ERROR_IO            (-7) /* disk error or damaged volume */
#define VFS_ERROR_NO_MEMORY     (-8)
#define VFS_ERROR_BAD_PATH      (-9) /* not absolute, or too long */

#define VFS_TYPE_FILE      0
#define VFS_TYPE_DIRECTORY 1

typedef struct
{
    uint32_t size; /* 0 for a directory */
    uint32_t type; /* VFS_TYPE_* */
} vfs_stat_t;

typedef struct
{
    uint32_t size;
    uint32_t type;
    char name[VFS_NAME_MAX + 1];
} vfs_dir_entry_t;

#endif
