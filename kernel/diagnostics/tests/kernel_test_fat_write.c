#include "kernel_test_fat_write.h"

#include <stdint.h>

#include "fat.h"
#include "heap.h"
#include "kernel_test_disk.h"
#include "kernel_test_vfs.h"
#include "lib/string.h"
#include "vfs.h"

/* Several clusters, in pieces that don't line up with sectors. */
#define DATA_SIZE 5000
#define PIECE     700

/* Keep in sync with tools/check-fat-disk.sh. */
#define KEPT_PATH "/docs/notes/Written by MyOS.txt"
#define KEPT_TEXT "MyOS wrote this\n"

/* Enough long names to make /docs/notes grow by several clusters. */
#define MANY_FILES 40

static uint8_t test_byte(uint32_t index)
{
    return (uint8_t)(index * 7 + index / 256);
}

/* Appends `size` bytes of the pattern to a file. Returns what fat_append last did. */
static int32_t test_append(fat_volume_t* volume, fat_entry_t* file, uint32_t size)
{
    uint8_t piece[PIECE];
    int32_t written = 0;

    for (uint32_t done = 0; done < size; done += (uint32_t)written)
    {
        uint32_t part = size - done < PIECE ? size - done : PIECE;

        for (uint32_t i = 0; i < part; ++i)
        {
            piece[i] = test_byte(done + i);
        }

        written = fat_append(volume, file, piece, part);

        if (written <= 0)
        {
            break;
        }
    }

    return written;
}

/* Whether the file at `path` is `size` bytes of the pattern. */
static int test_holds(const fat_volume_t* volume, const char* path, uint32_t size)
{
    fat_entry_t file;
    uint8_t piece[PIECE];

    if (!fat_find(volume, path, &file) || file.size != size)
    {
        return 0;
    }

    for (uint32_t done = 0; done < size; done += PIECE)
    {
        uint32_t part = size - done < PIECE ? size - done : PIECE;

        if (fat_read(volume, &file, done, piece, part) != (int32_t)part)
        {
            return 0;
        }

        for (uint32_t i = 0; i < part; ++i)
        {
            if (piece[i] != test_byte(done + i))
            {
                return 0;
            }
        }
    }

    return 1;
}

/* "/docs/notes/a longer name 07.txt" */
static void test_many_path(char* path, uint32_t number)
{
    static const char pattern[] = "/docs/notes/a longer name 00.txt";

    memcpy(path, pattern, sizeof(pattern));
    path[26] = (char)('0' + number / 10);
    path[27] = (char)('0' + number % 10);
}

int test_fat_write(void)
{
    block_device_t* disk = test_scratch_disk();
    fat_volume_t volume;
    fat_entry_t file;
    char path[40];

    if (disk == 0)
    {
        return 1;
    }

    if (!fat_mount(&volume, disk))
    {
        return 0;
    }

    /* Left by an earlier boot, or an interrupted one. */
    fat_delete(&volume, "/docs/notes/report.txt");
    fat_delete(&volume, "/docs/notes/Mixed Case report.text");
    fat_delete(&volume, KEPT_PATH);

    /* A short name and a long one. */
    int ok = fat_create(&volume, "/docs/notes/report.txt", &file) == 0 && file.size == 0 &&
             test_append(&volume, &file, DATA_SIZE) > 0 &&
             test_holds(&volume, "/docs/notes/report.txt", DATA_SIZE);

    ok = ok && fat_create(&volume, "/docs/notes/Mixed Case report.text", &file) == 0 &&
         test_append(&volume, &file, 10) == 10 &&
         test_holds(&volume, "/DOCS/NOTES/mixed case REPORT.TEXT", 10) &&
         test_holds(&volume, "/docs/notes/MIXEDC~1.TEX", 10);

    /* Creating it again empties it. */
    ok = ok && fat_create(&volume, "/docs/notes/report.txt", &file) == 0 && file.size == 0 &&
         file.first_cluster == 0 && test_append(&volume, &file, 3) == 3 &&
         test_holds(&volume, "/docs/notes/report.txt", 3);

    ok = ok && fat_delete(&volume, "/docs/notes/report.txt") == 0 &&
         fat_delete(&volume, "/docs/notes/Mixed Case report.text") == 0 &&
         !fat_find(&volume, "/docs/notes/report.txt", &file) &&
         !fat_find(&volume, "/docs/notes/MIXEDC~1.TEX", &file) &&
         fat_delete(&volume, "/docs/notes/report.txt") == FAT_ERROR_NOT_FOUND;

    ok = ok && fat_create(&volume, "/docs", &file) == FAT_ERROR_NOT_ALLOWED &&
         fat_delete(&volume, "/docs") == FAT_ERROR_NOT_ALLOWED &&
         fat_create(&volume, "/missing/file", &file) == FAT_ERROR_NOT_FOUND &&
         fat_create(&volume, "/docs/", &file) == FAT_ERROR_BAD_NAME &&
         fat_create(&volume, "/docs/..", &file) == FAT_ERROR_BAD_NAME &&
         fat_create(&volume, "/docs/what?", &file) == FAT_ERROR_BAD_NAME;

    for (uint32_t i = 0; ok && i < MANY_FILES; ++i)
    {
        test_many_path(path, i);
        ok = fat_create(&volume, path, &file) == 0 && test_append(&volume, &file, i) >= 0;
    }

    for (uint32_t i = 0; ok && i < MANY_FILES; ++i)
    {
        test_many_path(path, i);
        ok = test_holds(&volume, path, i) && fat_delete(&volume, path) == 0;
    }

    return ok && fat_create(&volume, KEPT_PATH, &file) == 0 &&
           fat_append(&volume, &file, KEPT_TEXT, sizeof(KEPT_TEXT) - 1) == sizeof(KEPT_TEXT) - 1;
}

/* A FAT12 volume in memory: boot sector, one table, one root sector, data. */
#define RAM_SECTORS      32
#define RAM_DATA_SECTORS (RAM_SECTORS - 3)
#define RAM_ROOT_ENTRIES 16
#define RAM_DATA_BYTES   (RAM_DATA_SECTORS * BLOCK_SECTOR_SIZE)

static int ram_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    memcpy(buffer, (uint8_t*)device->driver_data + lba * BLOCK_SECTOR_SIZE,
           count * BLOCK_SECTOR_SIZE);

    return 1;
}

static int ram_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    memcpy((uint8_t*)device->driver_data + lba * BLOCK_SECTOR_SIZE, buffer,
           count * BLOCK_SECTOR_SIZE);

    return 1;
}

static void ram_format(uint8_t* disk)
{
    memset(disk, 0, RAM_SECTORS * BLOCK_SECTOR_SIZE);

    disk[0] = 0xEB;
    disk[12] = BLOCK_SECTOR_SIZE >> 8; /* bytes per sector */
    disk[13] = 1;                      /* sectors per cluster */
    disk[14] = 1;                      /* reserved sectors */
    disk[16] = 1;                      /* tables */
    disk[17] = RAM_ROOT_ENTRIES;
    disk[19] = RAM_SECTORS;
    disk[22] = 1; /* sectors per table */
    disk[510] = 0x55;
    disk[511] = 0xAA;

    /* The two reserved entries. */
    disk[BLOCK_SECTOR_SIZE] = 0xF8;
    disk[BLOCK_SECTOR_SIZE + 1] = 0xFF;
    disk[BLOCK_SECTOR_SIZE + 2] = 0xFF;
}

int test_fat_full(void)
{
    uint8_t* memory = (uint8_t*)kmalloc(RAM_SECTORS * BLOCK_SECTOR_SIZE);

    if (memory == 0)
    {
        return 0;
    }

    block_device_t disk = {
        .name = "ram",
        .sector_count = RAM_SECTORS,
        .read = ram_read,
        .write = ram_write,
        .driver_data = memory,
    };
    fat_volume_t volume;
    fat_entry_t big;
    fat_entry_t file;
    char name[] = "/a";

    ram_format(memory);

    /* The volume takes what fits, then no more. */
    int ok = fat_mount(&volume, &disk) && fat_create(&volume, "/big", &big) == 0 &&
             test_append(&volume, &big, RAM_DATA_BYTES + 1) == FAT_ERROR_NO_SPACE &&
             big.size == RAM_DATA_BYTES && test_holds(&volume, "/big", RAM_DATA_BYTES);

    ok = ok && fat_create(&volume, "/small", &file) == 0 &&
         fat_append(&volume, &file, "x", 1) == FAT_ERROR_NO_SPACE && file.first_cluster == 0;

    /* Deleting gives it all back. */
    ok = ok && fat_delete(&volume, "/big") == 0 && fat_append(&volume, &file, "x", 1) == 1 &&
         fat_delete(&volume, "/small") == 0 && fat_create(&volume, "/big", &big) == 0 &&
         test_append(&volume, &big, RAM_DATA_BYTES) > 0 && fat_delete(&volume, "/big") == 0;

    /* The root directory can't grow. */
    for (uint32_t i = 0; ok && i < RAM_ROOT_ENTRIES; ++i)
    {
        name[1] = (char)('a' + i);
        ok = fat_create(&volume, name, &file) == 0;
    }

    ok = ok && fat_create(&volume, "/z", &file) == FAT_ERROR_NO_SPACE &&
         fat_delete(&volume, "/a") == 0 && fat_create(&volume, "/z", &file) == 0;

    kfree(memory);

    return ok;
}

/* Whether the first cluster of a directory starts with "." and ".." pointing at `up`. */
static int test_dot_entries(const fat_volume_t* volume, const char* path, uint32_t up)
{
    fat_entry_t directory;
    uint8_t sector[BLOCK_SECTOR_SIZE];

    if (!fat_find(volume, path, &directory) || !directory.directory ||
        !block_read(volume->device,
                    volume->data_lba + (directory.first_cluster - 2) * volume->sectors_per_cluster,
                    1, sector))
    {
        return 0;
    }

    /* Each entry is 32 bytes, with the low half of its cluster at byte 26. */
    return memcmp(sector, ".          ", 11) == 0 && memcmp(sector + 32, "..         ", 11) == 0 &&
           sector[26] == (uint8_t)directory.first_cluster && sector[32 + 26] == (uint8_t)up &&
           sector[32 + 27] == (uint8_t)(up >> 8);
}

/* Folders and renaming, on a volume in memory so that nothing is left behind. */
int test_fat_folders(void)
{
    uint8_t* memory = (uint8_t*)kmalloc(RAM_SECTORS * BLOCK_SECTOR_SIZE);

    if (memory == 0)
    {
        return 0;
    }

    block_device_t disk = {
        .name = "ram",
        .sector_count = RAM_SECTORS,
        .read = ram_read,
        .write = ram_write,
        .driver_data = memory,
    };
    fat_volume_t volume;
    fat_entry_t folder;
    fat_entry_t file;

    ram_format(memory);

    int ok = fat_mount(&volume, &disk) && fat_mkdir(&volume, "/Folder") == 0 &&
             fat_mkdir(&volume, "/Folder/A folder inside") == 0 &&
             fat_find(&volume, "/folder", &folder) && test_dot_entries(&volume, "/Folder", 0) &&
             test_dot_entries(&volume, "/Folder/A folder inside", folder.first_cluster) &&
             fat_mkdir(&volume, "/FOLDER") == FAT_ERROR_EXISTS &&
             fat_mkdir(&volume, "/none/x") == FAT_ERROR_NOT_FOUND &&
             fat_mkdir(&volume, "/what?") == FAT_ERROR_BAD_NAME;

    /* A short name to a long one, into a folder and out again. */
    ok = ok && fat_create(&volume, "/a.txt", &file) == 0 && test_append(&volume, &file, 600) > 0 &&
         fat_rename(&volume, "/a.txt", "/A much longer name.text") == 0 &&
         !fat_find(&volume, "/a.txt", &file) &&
         test_holds(&volume, "/A much longer name.text", 600) &&
         fat_rename(&volume, "/A much longer name.text", "/Folder/b.txt") == 0 &&
         !fat_find(&volume, "/A much longer name.text", &file) &&
         test_holds(&volume, "/Folder/b.txt", 600) &&
         fat_rename(&volume, "/Folder/b.txt", "/Folder/B.txt") == 0 &&
         fat_find(&volume, "/Folder/b.txt", &file) && strcmp(file.name, "B.txt") == 0;

    /* Nothing is replaced, and a folder stays where it is. */
    ok = ok && fat_create(&volume, "/c", &file) == 0 &&
         fat_rename(&volume, "/c", "/Folder/b.txt") == FAT_ERROR_EXISTS &&
         fat_rename(&volume, "/c", "/Folder") == FAT_ERROR_EXISTS &&
         fat_rename(&volume, "/none", "/d") == FAT_ERROR_NOT_FOUND &&
         fat_rename(&volume, "/c", "/bad.") == FAT_ERROR_BAD_NAME &&
         fat_rename(&volume, "/Folder", "/Folder/A folder inside/x") == FAT_ERROR_NOT_ALLOWED &&
         fat_rename(&volume, "/Folder", "/Renamed folder") == 0 &&
         test_holds(&volume, "/Renamed folder/B.txt", 600) &&
         fat_find(&volume, "/Renamed folder/A folder inside", &folder) && folder.directory;

    /* The same through the VFS, where open things keep their names. */
    if (ok && vfs_mount(&disk))
    {
        vfs_files_t files = {0};
        int handle = vfs_open(&files, "/c");

        ok = handle >= 0 && vfs_rename("/c", "/d") == VFS_ERROR_BUSY &&
             vfs_close(&files, handle) == 0 && vfs_rename("/c", "/d") == 0 &&
             vfs_mkdir("/d") == VFS_ERROR_EXISTS && vfs_mkdir("new") == VFS_ERROR_BAD_PATH &&
             vfs_rename("/d", "e") == VFS_ERROR_BAD_PATH &&
             vfs_rename("/", "/e") == VFS_ERROR_NOT_FOUND && vfs_mkdir("/new") == 0;

        vfs_close_all(&files);
        test_vfs_restore();
    }
    else
    {
        ok = 0;
    }

    kfree(memory);

    return ok;
}

int test_vfs_write(void)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    vfs_files_t files = {0};
    vfs_stat_t stat;
    heap_stats_t before;
    heap_stats_t after;
    char text[8];
    static const char path[] = "/docs/notes/vfs.txt";

    vfs_delete(path); /* left by an interrupted run */
    heap_get_stats(&before);

    int writer = vfs_create(&files, path);
    int ok = writer == 0 && vfs_write(&files, writer, "one ", 4) == 4 &&
             vfs_write(&files, writer, "two", 3) == 3 && vfs_write(&files, writer, "", 0) == 0 &&
             vfs_read(&files, writer, text, sizeof(text)) == 0 && vfs_stat(path, &stat) == 0 &&
             stat.size == 7;

    /* While it is open it can be read, but not emptied or removed. */
    int reader = vfs_open(&files, path);

    ok = ok && reader == 1 && vfs_read(&files, reader, text, sizeof(text)) == 7 &&
         memcmp(text, "one two", 7) == 0 &&
         vfs_write(&files, reader, "x", 1) == VFS_ERROR_NOT_WRITABLE &&
         vfs_close(&files, writer) == 0 && vfs_create(&files, path) == VFS_ERROR_BUSY &&
         vfs_delete(path) == VFS_ERROR_BUSY && vfs_close(&files, reader) == 0;

    ok = ok && vfs_delete(path) == 0 && vfs_stat(path, &stat) == VFS_ERROR_NOT_FOUND &&
         vfs_delete(path) == VFS_ERROR_NOT_FOUND && vfs_delete("/docs") == VFS_ERROR_NOT_WRITABLE &&
         vfs_create(&files, "/docs") == VFS_ERROR_NOT_WRITABLE &&
         vfs_create(&files, "/docs/a:b") == VFS_ERROR_BAD_PATH &&
         vfs_create(&files, "file") == VFS_ERROR_BAD_PATH;

    vfs_close_all(&files);
    heap_get_stats(&after);
    test_vfs_restore();

    return ok && after.used_bytes == before.used_bytes;
}
