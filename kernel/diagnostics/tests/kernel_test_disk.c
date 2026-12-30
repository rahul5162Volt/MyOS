#include "kernel_test_disk.h"
#include "cpu.h"
#include "time/timer.h"

#include <stdint.h>

#include "ahci.h"
#include "block.h"
#include "block_cache.h"
#include "boot_disk.h"
#include "heap.h"
#include "kprintf.h"
#include "lib/string.h"
#include "vm_layout.h"
#include "sched/thread.h"

#define TEST_SCRATCH_MARK "MYOS SCRATCH DISK"
/* More than one ATA command can carry. tools/qemu-test.sh checks these. */
#define TEST_LONG_LBA      256
#define TEST_LONG_SECTORS  257
#define TEST_WORDS         (BLOCK_SECTOR_SIZE / 4)
#define TEST_THREADS       2
#define TEST_THREAD_LBA    1024
#define TEST_THREAD_ROUNDS 16
/* Where stage 2 loads the kernel from: after the boot sector and stage 2. */
#define TEST_KERNEL_ADDRESS 0x10000

static uint32_t test_sector[TEST_WORDS];

block_device_t* test_scratch_disk(void)
{
    static uint32_t first[TEST_WORDS];

    for (uint32_t i = 0; i < block_device_count(); ++i)
    {
        block_device_t* device = block_get(i);

        if (block_read(device, 0, 1, first) &&
            memcmp(first, TEST_SCRATCH_MARK, sizeof(TEST_SCRATCH_MARK) - 1) == 0)
        {
            return device;
        }
    }

    return 0;
}

static int test_blank_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    (void)device;
    (void)lba;
    memset(buffer, 0, count * BLOCK_SECTOR_SIZE);

    return 1;
}

block_device_t* test_blank_disk(void)
{
    static block_device_t disk = {.name = "blank", .sector_count = 2880, .read = test_blank_read};

    return &disk;
}

static int test_fake_transfer(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    (void)lba;
    (void)count;
    (void)buffer;

    ++*(uint32_t*)device->driver_data;

    return 1;
}

static int test_fake_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    return test_fake_transfer(device, lba, count, (void*)buffer);
}

int test_disk_block_bounds(void)
{
    uint32_t calls = 0;
    block_device_t fake = {"fake", 100, test_fake_transfer, test_fake_write, &calls, 0};

    int accepted = block_read(&fake, 0, 100, test_sector) && block_write(&fake, 99, 1, test_sector);

    int refused =
        !block_read(&fake, 100, 1, test_sector) && !block_write(&fake, 99, 2, test_sector) &&
        !block_read(&fake, 1, 0xFFFFFFFF, test_sector) && !block_read(0, 0, 1, test_sector);

    return accepted && refused && calls == 2;
}

int test_volume_has_kernel(block_device_t* disk, uint32_t volume_lba)
{
    static uint8_t sector[BLOCK_SECTOR_SIZE];

    if (disk == 0 || !block_read(disk, volume_lba, 1, sector))
    {
        return 0;
    }

    /* The boot sector says how many sectors are reserved. */
    uint32_t reserved = (uint32_t)sector[14] | (uint32_t)sector[15] << 8;

    for (uint32_t i = 1; i < reserved; ++i)
    {
        if (block_read(disk, volume_lba + i, 1, sector) &&
            memcmp(sector, PHYS_TO_VIRT(TEST_KERNEL_ADDRESS), sizeof(sector)) == 0)
        {
            return 1;
        }
    }

    return 0;
}

int test_disk_read(void)
{
    const uint8_t* bytes = (const uint8_t*)test_sector;
    block_device_t* boot = boot_disk_find();
    int scratch = test_scratch_disk() != 0;

    if (boot == 0)
    {
        kprintf("no disk, read test skipped\n");
        return 1;
    }

    if (!block_read(boot, 0, 1, test_sector) || bytes[510] != 0x55 || bytes[511] != 0xAA)
    {
        return 0;
    }

    /* Only in the test setup is the first disk known to be ours. */
    /* The RAM copy starts at the volume. */
    return !scratch || boot == boot_disk_memory() ||
           test_volume_has_kernel(boot, BOOT_DISK_VOLUME_START);
}

/* Each word tells which sector and position it belongs to. */
static void test_fill(uint32_t* words, uint32_t lba, uint32_t count, uint32_t salt)
{
    for (uint32_t i = 0; i < count * TEST_WORDS; ++i)
    {
        words[i] = salt + lba + i / TEST_WORDS + (i % TEST_WORDS) * 0x10000;
    }
}

static int test_round_trip(block_device_t* disk, uint32_t lba, uint32_t count, uint32_t salt)
{
    uint32_t size = count * BLOCK_SECTOR_SIZE;
    uint32_t* written = kmalloc(size);
    uint32_t* read = kmalloc(size);
    int ok = written != 0 && read != 0;

    if (ok)
    {
        test_fill(written, lba, count, salt);
        memset(read, 0, size);
        ok = block_write(disk, lba, count, written);

        /* Read from the disk itself, not from the cache. */
        block_cache_forget(disk);
        ok = ok && block_read(disk, lba, count, read) && memcmp(written, read, size) == 0;
    }

    kfree(written);
    kfree(read);

    return ok;
}

int test_disk_write(void)
{
    block_device_t* disk = test_scratch_disk();

    if (disk == 0)
    {
        kprintf("no scratch disk, write test skipped\n");
        return 1;
    }

    return test_round_trip(disk, TEST_LONG_LBA, TEST_LONG_SECTORS, 0) &&
           test_round_trip(disk, disk->sector_count - 1, 1, 0) &&
           !block_write(disk, disk->sector_count, 1, test_sector);
}

typedef struct
{
    block_device_t* disk;
    uint32_t number;
    int ok;
} test_worker_t;

static void test_worker(void* argument)
{
    test_worker_t* worker = argument;
    uint32_t lba = TEST_THREAD_LBA + worker->number * TEST_THREAD_ROUNDS * 4;

    worker->ok = 1;

    for (uint32_t i = 0; worker->ok && i < TEST_THREAD_ROUNDS; ++i)
    {
        worker->ok = test_round_trip(worker->disk, lba + i * 4, 4, (worker->number + 1) << 24);
    }
}

int test_disk_threads(void)
{
    block_device_t* disk = test_scratch_disk();
    test_worker_t workers[TEST_THREADS];
    thread_t* threads[TEST_THREADS];
    int ok = 1;

    if (disk == 0)
    {
        kprintf("no scratch disk, thread test skipped\n");
        return 1;
    }

    for (uint32_t i = 0; i < TEST_THREADS; ++i)
    {
        workers[i] = (test_worker_t){disk, i, 0};
        threads[i] = thread_create("disk", test_worker, &workers[i]);
    }

    for (uint32_t i = 0; i < TEST_THREADS; ++i)
    {
        if (threads[i] == 0)
        {
            ok = 0;
            continue;
        }

        thread_join(threads[i]);
        ok = ok && workers[i].ok;
    }

    return ok;
}

int test_disk_ahci_command(void)
{
    static ahci_table_t table;
    static const uint32_t pages[2] = {0x200000, 0x300000};

    /* Nine sectors: a full page and one sector of the next. */
    uint32_t regions = ahci_build_command(&table, AHCI_CMD_WRITE_DMA, 0x12345678, 9, pages);
    static const uint8_t fis[14] = {0x27, 0x80, 0x35, 0, 0x78, 0x56, 0x34,
                                    0x40, 0x12, 0,    0, 0,    9,    0};

    return regions == 2 && memcmp(table.fis, fis, sizeof(fis)) == 0 &&
           table.regions[0].address == pages[0] && table.regions[0].size == 4095 &&
           table.regions[1].address == pages[1] && table.regions[1].size == BLOCK_SECTOR_SIZE - 1;
}

int test_disk_ahci_recovery(void)
{
    block_device_t* disk = ahci_first_disk();

    if (disk == 0)
    {
        kprintf("no SATA disk, nothing to recover\n");
        return 1;
    }

    /* Past the block layer, which would refuse it: the disk itself must. */
    int refused = !disk->read(disk, disk->sector_count, 1, test_sector);

    block_cache_forget(disk);

    return refused && block_read(disk, 0, 1, test_sector);
}

#define TEST_CACHE_SECTORS (BLOCK_CACHE_SECTORS + BLOCK_CACHE_TRANSFER_MAX + 1)

/* A disk that holds no data: every word follows from the sector and `salt`. */
typedef struct
{
    uint32_t reads;
    uint32_t writes;
    uint32_t salt;
    int broken;
} test_cache_disk_t;

static int test_cache_disk_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    test_cache_disk_t* state = device->driver_data;

    ++state->reads;
    test_fill(buffer, lba, count, state->salt);

    return !state->broken;
}

static int test_cache_disk_write(block_device_t* device, uint32_t lba, uint32_t count,
                                 const void* buffer)
{
    test_cache_disk_t* state = device->driver_data;

    (void)lba;
    (void)count;

    ++state->writes;
    state->salt = *(const uint32_t*)buffer - lba;

    return !state->broken;
}

/* One sector, and whether it holds what `salt` says. */
static int test_cache_sector(block_device_t* disk, uint32_t lba, uint32_t salt)
{
    return block_read(disk, lba, 1, test_sector) && test_sector[0] == salt + lba &&
           test_sector[1] == salt + lba + 0x10000;
}

int test_disk_cache(void)
{
    static test_cache_disk_t state;
    static block_device_t disk;

    state = (test_cache_disk_t){0, 0, 0x1000000, 0};
    disk = (block_device_t){
        "cache", TEST_CACHE_SECTORS, test_cache_disk_read, test_cache_disk_write, &state, 1};

    /* The second read comes from memory. */
    int ok = test_cache_sector(&disk, 7, 0x1000000) && test_cache_sector(&disk, 7, 0x1000000) &&
             state.reads == 1;

    /* A write reaches the disk at once, and is what reads back. */
    test_fill(test_sector, 7, 1, 0x2000000);
    ok = ok && block_write(&disk, 7, 1, test_sector) && state.writes == 1 &&
         test_cache_sector(&disk, 7, 0x2000000) && state.reads == 1;

    /* After a failed write the sector is read again. */
    state.broken = 1;
    ok = ok && !block_write(&disk, 7, 1, test_sector);
    state.broken = 0;
    ok = ok && test_cache_sector(&disk, 7, 0x2000000) && state.reads == 2;

    /* A failed read leaves nothing behind. */
    state.broken = 1;
    ok = ok && !block_read(&disk, 8, 1, test_sector);
    state.broken = 0;
    ok = ok && test_cache_sector(&disk, 8, 0x2000000) && state.reads == 6;

    /* More sectors than fit: old ones are pushed out, and none are mixed up. */
    for (uint32_t lba = 0; ok && lba < TEST_CACHE_SECTORS; ++lba)
    {
        ok = test_cache_sector(&disk, lba, 0x2000000);
    }

    uint32_t reads = state.reads;

    ok = ok && test_cache_sector(&disk, TEST_CACHE_SECTORS - 1, 0x2000000) &&
         state.reads == reads && test_cache_sector(&disk, 7, 0x2000000) && state.reads == reads + 1;

    /* A long transfer is not kept. */
    uint32_t count = BLOCK_CACHE_TRANSFER_MAX + 1;
    uint32_t* many = kmalloc(count * BLOCK_SECTOR_SIZE);

    reads = state.reads;
    ok = ok && many != 0 && block_read(&disk, 0, count, many) &&
         block_read(&disk, 0, count, many) && state.reads == reads + 2;

    kfree(many);

    /* Forgetting a device sends the next read back to it. */
    block_cache_forget(&disk);
    reads = state.reads;
    ok = ok && test_cache_sector(&disk, 7, 0x2000000) && state.reads == reads + 1;

    block_cache_forget(&disk);

    return ok;
}

/* A disk that fails its next `failures` transfers. */
typedef struct
{
    uint32_t failures;
    uint32_t calls;
} test_flaky_disk_t;

static int test_flaky_transfer(block_device_t* device)
{
    test_flaky_disk_t* state = device->driver_data;

    ++state->calls;

    if (state->failures == 0)
    {
        return 1;
    }

    --state->failures;

    return 0;
}

static int test_flaky_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    (void)lba;
    (void)count;
    (void)buffer;

    return test_flaky_transfer(device);
}

static int test_flaky_write(block_device_t* device, uint32_t lba, uint32_t count,
                            const void* buffer)
{
    (void)lba;
    (void)count;
    (void)buffer;

    return test_flaky_transfer(device);
}

int test_disk_retry(void)
{
    test_flaky_disk_t state = {BLOCK_ATTEMPTS - 1, 0};
    block_device_t disk = {"flaky", 8, test_flaky_read, test_flaky_write, &state, 0};

    int ok = block_read(&disk, 0, 1, test_sector) && state.calls == BLOCK_ATTEMPTS;

    state = (test_flaky_disk_t){BLOCK_ATTEMPTS - 1, 0};
    ok = ok && block_write(&disk, 0, 1, test_sector) && state.calls == BLOCK_ATTEMPTS;

    /* A disk that keeps failing is reported, not tried for ever. */
    state = (test_flaky_disk_t){BLOCK_ATTEMPTS, 0};
    ok = ok && !block_write(&disk, 0, 1, test_sector) && state.calls == BLOCK_ATTEMPTS;

    return ok;
}

/* How many ticks a limit of `milliseconds` lasts. */
static uint32_t test_limit_ticks(uint32_t milliseconds)
{
    uint64_t start = timer_ticks();
    uint64_t deadline = timer_deadline(milliseconds);

    while (!timer_expired(deadline))
    {
    }

    return (uint32_t)(timer_ticks() - start);
}

int test_disk_wait_time(void)
{
    /* Wide margins: a busy host can delay or bunch up the ticks. */
    uint32_t ticks = test_limit_ticks(200);
    int ok = ticks >= 10 && ticks <= 60;

    /* With interrupts off the ticks stand still, and the limit still ends. */
    uint32_t flags = cpu_irq_save();

    ok = ok && test_limit_ticks(20) == 0;

    cpu_irq_restore(flags);

    return ok;
}
