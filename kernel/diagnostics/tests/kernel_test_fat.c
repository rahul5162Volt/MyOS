#include "kernel_test_fat.h"

#include <stdint.h>

#include "block.h"
#include "fat.h"
#include "heap.h"
#include "kernel_test_disk.h"
#include "kprintf.h"
#include "lib/string.h"

#define TEST_BIG_BYTES  20000
#define TEST_MANY_FILES 40
#define TEST_ROOT_ITEMS 7

/* Returns 0 if there is no scratch disk (the caller then skips). */
static int test_scratch_volume(fat_volume_t* volume, int* mounted)
{
    block_device_t* disk = test_scratch_disk();

    if (disk == 0)
    {
        kprintf("no scratch disk, FAT test skipped\n");
        return 0;
    }

    *mounted = fat_mount(volume, disk);

    return 1;
}

int test_fat_mount(void)
{
    fat_volume_t volume;
    int mounted;
    int boot_refused = block_get(0) == 0 || block_get(0) == test_scratch_disk() ||
                       !fat_mount(&volume, block_get(0));

    if (!test_scratch_volume(&volume, &mounted))
    {
        return boot_refused;
    }

    if (mounted)
    {
        kprintf("FAT%u volume, %u clusters\n", (unsigned)volume.type,
                (unsigned)volume.cluster_count);
    }

    return mounted && boot_refused;
}

static int test_contents(const fat_volume_t* volume, const char* path, const char* expected)
{
    fat_entry_t entry;
    char text[32];
    uint32_t length = strlen(expected);

    return fat_find(volume, path, &entry) && !entry.directory && entry.size == length &&
           fat_read(volume, &entry, 0, text, sizeof(text)) == (int32_t)length &&
           memcmp(text, expected, length) == 0;
}

int test_fat_names(void)
{
    fat_volume_t volume;
    fat_entry_t entry;
    int mounted;

    if (!test_scratch_volume(&volume, &mounted))
    {
        return 1;
    }

    return mounted && test_contents(&volume, "/HELLO.TXT", "Hello from FAT\n") &&
           test_contents(&volume, "hello.txt", "Hello from FAT\n") &&
           test_contents(&volume, "/a LONG file NAME.txt", "A long name\n") &&
           test_contents(&volume, "/ALONGF~1.TXT", "A long name\n") &&
           test_contents(&volume, "//docs/Notes/deep.txt", "Deep down\n") &&
           test_contents(&volume, "/empty.txt", "") && fat_find(&volume, "/", &entry) &&
           entry.directory && fat_find(&volume, "/docs/", &entry) && entry.directory &&
           !fat_find(&volume, "/HELLO", &entry) && !fat_find(&volume, "/HELLO.TXTX", &entry) &&
           !fat_find(&volume, "/HELLO.TXT/", &entry) &&
           !fat_find(&volume, "/HELLO.TXT/x", &entry) &&
           !fat_find(&volume, "/deleted.txt", &entry) && !fat_find(&volume, "/notes", &entry);
}

/* Number of entries in a directory, or -1 on an error. */
static int test_count(const fat_volume_t* volume, const char* path)
{
    fat_entry_t entry;
    fat_dir_t dir;
    int count = 0;
    int result;

    if (!fat_find(volume, path, &entry) || !fat_dir_open(volume, &entry, &dir))
    {
        return -1;
    }

    while ((result = fat_dir_next(&dir, &entry)) == 1)
    {
        ++count;
    }

    return result == 0 ? count : -1;
}

int test_fat_directories(void)
{
    fat_volume_t volume;
    fat_entry_t entry;
    int mounted;
    int ok;

    if (!test_scratch_volume(&volume, &mounted))
    {
        return 1;
    }

    ok = mounted && test_count(&volume, "/") == TEST_ROOT_ITEMS &&
         test_count(&volume, "/docs") == 1 && test_count(&volume, "/many") == TEST_MANY_FILES &&
         test_count(&volume, "/HELLO.TXT") == -1;

    /* "entry 00.txt" to "entry 39.txt": long names, over several clusters. */
    for (int i = 0; ok && i < TEST_MANY_FILES; ++i)
    {
        char path[] = "/many/entry 00.txt";

        path[12] = (char)('0' + i / 10);
        path[13] = (char)('0' + i % 10);
        ok = fat_find(&volume, path, &entry) && memcmp(entry.name, path + 6, 13) == 0;
    }

    return ok;
}

/* Reads `size` bytes at `offset` and checks them against the file's pattern. */
static int test_slice(const fat_volume_t* volume, const fat_entry_t* file, uint8_t* buffer,
                      uint32_t offset, uint32_t size)
{
    uint32_t expected = offset >= TEST_BIG_BYTES ? 0 : TEST_BIG_BYTES - offset;

    expected = size < expected ? size : expected;

    if (fat_read(volume, file, offset, buffer, size) != (int32_t)expected)
    {
        return 0;
    }

    for (uint32_t i = 0; i < expected; ++i)
    {
        uint32_t position = offset + i;

        if (buffer[i] != (uint8_t)((position / 4) >> (8 * (position % 4))))
        {
            return 0;
        }
    }

    return 1;
}

int test_fat_large_file(void)
{
    fat_volume_t volume;
    fat_entry_t file;
    int mounted;

    if (!test_scratch_volume(&volume, &mounted))
    {
        return 1;
    }

    uint8_t* buffer = kmalloc(TEST_BIG_BYTES);
    int ok = buffer != 0 && mounted && fat_find(&volume, "/big.bin", &file) &&
             file.size == TEST_BIG_BYTES;

    /* Whole, odd edges, over the jump between the pieces, and past the end. */
    ok = ok && test_slice(&volume, &file, buffer, 0, TEST_BIG_BYTES) &&
         test_slice(&volume, &file, buffer, 1, 3) &&
         test_slice(&volume, &file, buffer, 511, 1026) &&
         test_slice(&volume, &file, buffer, 10239, 2050) &&
         test_slice(&volume, &file, buffer, TEST_BIG_BYTES - 5, 100) &&
         test_slice(&volume, &file, buffer, TEST_BIG_BYTES, 1);

    kfree(buffer);

    return ok;
}

/* A FAT12 volume in memory: boot sector, one FAT, one root sector, data. */
#define TEST_RAM_SECTORS 16
#define TEST_RAM_FAT     1
#define TEST_RAM_ROOT    2
#define TEST_RAM_DATA    3

static int test_ram_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    memcpy(buffer, (uint8_t*)device->driver_data + lba * BLOCK_SECTOR_SIZE,
           count * BLOCK_SECTOR_SIZE);

    return 1;
}

static void test_ram_format(uint8_t* image)
{
    /* Offset and value of each parameter that is not zero. */
    static const uint8_t boot[][2] = {
        {0, 0xEB},
        {12, 2}, /* jump, 512 bytes per sector */
        {13, 1},
        {14, 1}, /* 1 sector per cluster, 1 reserved */
        {16, 1},
        {17, 16}, /* 1 FAT, 16 root entries */
        {19, TEST_RAM_SECTORS},
        {22, 1}, /* size, sectors per FAT */
    };
    uint8_t* fat = image + TEST_RAM_FAT * BLOCK_SECTOR_SIZE;
    uint8_t* root = image + TEST_RAM_ROOT * BLOCK_SECTOR_SIZE;
    uint8_t* directory = image + TEST_RAM_DATA * BLOCK_SECTOR_SIZE;

    memset(image, 0, TEST_RAM_SECTORS * BLOCK_SECTOR_SIZE);

    for (uint32_t i = 0; i < sizeof(boot) / sizeof(boot[0]); ++i)
    {
        image[boot[i][0]] = boot[i][1];
    }

    image[510] = 0x55;
    image[511] = 0xAA;

    /* Clusters 2 and 3: a directory and a file whose chains lead back to themselves. */
    static const uint8_t table[] = {0xF8, 0xFF, 0xFF, 0x02, 0x30, 0x00};

    memcpy(fat, table, sizeof(table));

    /* LOOP (directory, cluster 2), LONG (cluster 3), WILD (cluster 999). */
    memcpy(root, "LOOP       \x10", 12);
    root[26] = 2;
    memcpy(root + 32, "LONG       ", 11);
    root[32 + 26] = 3;
    root[32 + 29] = 0x10; /* 4096 bytes */
    memcpy(root + 64, "WILD       ", 11);
    root[64 + 26] = 0xE7;
    root[64 + 27] = 0x03;
    root[64 + 28] = 1;

    /* Fill the looping directory with deleted entries, so nothing ends it early. */
    for (uint32_t i = 0; i < BLOCK_SECTOR_SIZE; i += 32)
    {
        directory[i] = 0xE5;
    }
}

int test_fat_damaged(void)
{
    uint8_t* image = kmalloc(TEST_RAM_SECTORS * BLOCK_SECTOR_SIZE);
    block_device_t disk = {"ram", TEST_RAM_SECTORS, test_ram_read, 0, image};
    fat_volume_t volume;
    fat_entry_t entry;
    uint8_t bytes[8];

    if (image == 0)
    {
        return 0;
    }

    test_ram_format(image);

    /* A directory that loops is an error, and so is a path through it. */
    int ok = fat_mount(&volume, &disk) && test_count(&volume, "/loop") == -1 &&
             !fat_find(&volume, "/loop/x", &entry);

    /* A looping file is still bounded by its size. */
    ok = ok && fat_find(&volume, "/long", &entry) && fat_read(&volume, &entry, 4000, bytes, 8) == 8;

    /* A chain that ends too soon, or starts outside the volume. */
    image[TEST_RAM_FAT * BLOCK_SECTOR_SIZE + 4] = 0xF0;
    image[TEST_RAM_FAT * BLOCK_SECTOR_SIZE + 5] = 0xFF;
    ok = ok && fat_read(&volume, &entry, 600, bytes, 8) == -1 &&
         fat_find(&volume, "/wild", &entry) && fat_read(&volume, &entry, 0, bytes, 1) == -1;

    /* A volume bigger than its disk is refused. */
    disk.sector_count = TEST_RAM_SECTORS - 1;
    ok = ok && !fat_mount(&volume, &disk);

    kfree(image);

    return ok;
}
