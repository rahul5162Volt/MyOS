#include "kernel_test_vfs.h"

#include <stdint.h>

#include "heap.h"
#include "kernel_test_disk.h"
#include "lib/string.h"
#include "vfs.h"

#define TEST_ROOT_ITEMS 6

int test_vfs_mount_scratch(void)
{
    block_device_t* disk = test_scratch_disk();

    return disk != 0 && vfs_mount(disk);
}

void test_vfs_restore(void)
{
    vfs_unmount();
    vfs_mount_first();
}

/* A scratch disk without a volume on it is a failure, not a skip. */
static int test_skipped(void)
{
    return test_scratch_disk() == 0;
}

int test_vfs_open_read(void)
{
    if (!test_vfs_mount_scratch())
    {
        return test_skipped();
    }

    vfs_files_t files = {0};
    heap_stats_t before;
    heap_stats_t after;
    char text[32];

    heap_get_stats(&before);

    int first = vfs_open(&files, "/HELLO.TXT");
    int second = vfs_open(&files, "/docs/notes/deep.txt");

    /* Two handles, each with a position of its own. */
    int ok = first == 0 && second == 1 && vfs_read(&files, first, text, 6) == 6 &&
             vfs_read(&files, second, text + 16, 4) == 4 &&
             vfs_read(&files, first, text + 6, sizeof(text) - 6) == 9 &&
             memcmp(text, "Hello from FAT\n", 15) == 0 && memcmp(text + 16, "Deep", 4) == 0 &&
             vfs_read(&files, first, text, sizeof(text)) == 0;

    /* A closed handle is dead, and its number is used again. */
    ok = ok && vfs_close(&files, first) == 0 && vfs_close(&files, first) == VFS_ERROR_BAD_HANDLE &&
         vfs_read(&files, first, text, 1) == VFS_ERROR_BAD_HANDLE &&
         vfs_open(&files, "/empty.txt") == first && vfs_read(&files, first, text, 1) == 0;

    vfs_close_all(&files);
    heap_get_stats(&after);
    test_vfs_restore();

    return ok && after.used_bytes == before.used_bytes;
}

int test_vfs_directories(void)
{
    if (!test_vfs_mount_scratch())
    {
        return test_skipped();
    }

    vfs_files_t files = {0};
    vfs_dir_entry_t entry;
    vfs_stat_t stat;
    int count = 0;
    int found = 0;
    int result;

    int ok = vfs_stat("/big.bin", &stat) == 0 && stat.type == VFS_TYPE_FILE && stat.size == 20000 &&
             vfs_stat("/docs", &stat) == 0 && stat.type == VFS_TYPE_DIRECTORY && stat.size == 0;

    int root = vfs_open(&files, "/");

    while (root >= 0 && (result = vfs_read_dir(&files, root, &entry)) == 1)
    {
        ++count;

        if (strlen(entry.name) == 4 && memcmp(entry.name, "docs", 4) == 0)
        {
            found = entry.type == VFS_TYPE_DIRECTORY;
        }
    }

    /* The end stays the end. */
    ok = ok && root >= 0 && result == 0 && count == TEST_ROOT_ITEMS && found &&
         vfs_read_dir(&files, root, &entry) == 0;

    vfs_close_all(&files);
    test_vfs_restore();

    return ok;
}

int test_vfs_errors(void)
{
    vfs_files_t files = {0};
    vfs_dir_entry_t entry;
    vfs_stat_t stat;
    char byte;

    vfs_unmount();

    int ok = vfs_open(&files, "/HELLO.TXT") == VFS_ERROR_NOT_FOUND;

    if (!test_vfs_mount_scratch())
    {
        test_vfs_restore();
        return ok && test_skipped();
    }

    char long_path[VFS_PATH_MAX + 1];

    memset(long_path, '/', VFS_PATH_MAX);
    long_path[VFS_PATH_MAX] = '\0';

    ok = ok && vfs_open(&files, "/missing") == VFS_ERROR_NOT_FOUND &&
         vfs_stat("/missing", &stat) == VFS_ERROR_NOT_FOUND &&
         vfs_open(&files, "HELLO.TXT") == VFS_ERROR_BAD_PATH &&
         vfs_open(&files, "") == VFS_ERROR_BAD_PATH &&
         vfs_open(&files, long_path) == VFS_ERROR_BAD_PATH &&
         vfs_read(&files, -1, &byte, 1) == VFS_ERROR_BAD_HANDLE &&
         vfs_read(&files, VFS_MAX_OPEN, &byte, 1) == VFS_ERROR_BAD_HANDLE;

    ok = ok && vfs_open(&files, "/") == 0 && vfs_open(&files, "/HELLO.TXT") == 1 &&
         vfs_read(&files, 0, &byte, 1) == VFS_ERROR_IS_DIRECTORY &&
         vfs_read_dir(&files, 1, &entry) == VFS_ERROR_NOT_DIRECTORY;

    for (int handle = 2; ok && handle < VFS_MAX_OPEN; ++handle)
    {
        ok = vfs_open(&files, "/HELLO.TXT") == handle;
    }

    ok = ok && vfs_open(&files, "/HELLO.TXT") == VFS_ERROR_TOO_MANY_OPEN;

    /* A disk without a volume leaves the mounted one in place. */
    ok = ok && (block_get(0) == test_scratch_disk() || !vfs_mount(block_get(0))) &&
         vfs_stat("/HELLO.TXT", &stat) == 0;

    vfs_close_all(&files);
    test_vfs_restore();

    return ok;
}
