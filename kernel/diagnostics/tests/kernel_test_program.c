#include "boot_disk.h"
#include "kernel_test_program.h"

#include <stdint.h>

#include "console/console.h"
#include "heap.h"
#include "kernel_test_disk.h"
#include "kernel_test_vfs.h"
#include "kprintf.h"
#include "lib/string.h"
#include "memory.h"
#include "paging.h"
#include "process/elf.h"
#include "process/program.h"
#include "vfs.h"
#include "vm_layout.h"

#define TEST_PROGRAM        "/bin/hello.elf"
#define TEST_EXIT_OK        42 /* HELLO_OK in user/hello.c */
#define TEST_LIBRARY        "/bin/libtest.elf"
#define TEST_LIBRARY_LINE   "libtest: -42 4294967295 00beef ok  |" /* as user/libtest.c prints it */
#define TEST_IMAGE_MAX      32768
#define KERNEL_TEST_ADDRESS 0xC0010000u
/* The 32-bit build's hello and libtest, which the 64-bit kernel runs too. */
#define TEST_PROGRAM_32 "/bin/hello32.elf"
#define TEST_LIBRARY_32 "/bin/libt32.elf"

/* The headers of the programs this kernel's build makes. */
#if ARCH_RUNS_64BIT_PROGRAMS
typedef elf64_header_t test_header_t;
typedef elf64_segment_t test_segment_t;
#define TEST_OTHER_CLASS   ELF_CLASS_32
#define TEST_OTHER_MACHINE ELF_MACHINE_386
#else
typedef elf_header_t test_header_t;
typedef elf_segment_t test_segment_t;
#define TEST_OTHER_CLASS   ELF_CLASS_64
#define TEST_OTHER_MACHINE ELF_MACHINE_X86_64
#endif

/* Two copies at once: each must find its own data untouched. */
static int test_run_pair(void)
{
    process_t* first = 0;
    process_t* second = 0;
    int first_code = 0;
    int second_code = 0;

    int ok = program_start(TEST_PROGRAM, &first) == 0 && program_start(TEST_PROGRAM, &second) == 0;

    ok = (first == 0 || process_wait(first, &first_code)) && ok;
    ok = (second == 0 || process_wait(second, &second_code)) && ok;

    return ok && first_code == TEST_EXIT_OK && second_code == TEST_EXIT_OK;
}

int test_program_run(void)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    heap_stats_t before;
    heap_stats_t after;

    /* The first round may grow the heap, which never shrinks. */
    int ok = test_run_pair();
    uint32_t pages = memory_get_free_pages();

    heap_get_stats(&before);
    ok = ok && test_run_pair();
    heap_get_stats(&after);
    test_vfs_restore();

    return ok && memory_get_free_pages() == pages && after.used_bytes == before.used_bytes;
}

/* The whole file, read to its end, starts like a program. */
static int test_is_program(const char* path)
{
    vfs_files_t files = {0};
    vfs_stat_t stat;
    uint8_t block[512];
    uint32_t size = 0;
    int32_t count = 0;
    int ok = vfs_stat(path, &stat) == 0;
    int handle = vfs_open(&files, path);

    while (ok && handle >= 0 && (count = vfs_read(&files, handle, block, sizeof(block))) > 0)
    {
        ok = size != 0 || memcmp(block, "\177ELF", 4) == 0;
        size += (uint32_t)count;
    }

    vfs_close_all(&files);

    return ok && handle >= 0 && count == 0 && size == stat.size;
}

/*
 * os.bin must work on its own: its volume holds the programs. Run from
 * the copy in RAM, which is what a PC booted from USB has.
 */
int test_boot_programs(void)
{
    block_device_t* disk = boot_disk_memory();
    int ok = disk != 0 && vfs_mount(disk) && test_is_program("/bin/menu.elf") &&
             test_is_program("/bin/sh.elf") && test_is_program("/bin/edit.elf");
    process_t* process = 0;
    int code = 0;

    ok = ok && program_start(TEST_PROGRAM, &process) == 0;
    /* A 64-bit kernel takes the 64-bit build of a program in /bin. */
    ok = ok && process->wide == ARCH_RUNS_64BIT_PROGRAMS;
    ok = (process == 0 || process_wait(process, &code)) && ok && code == TEST_EXIT_OK;

    test_vfs_restore();

    return ok;
}

/* The test program's file, in a heap block the caller frees. */
static uint8_t* test_read_program(uint32_t* size)
{
    vfs_files_t files = {0};
    uint8_t* image = (uint8_t*)kmalloc(TEST_IMAGE_MAX);
    int handle = vfs_open(&files, TEST_PROGRAM);
    int32_t count = 0;

    *size = 0;

    while (image != 0 && handle >= 0 &&
           (count = vfs_read(&files, handle, image + *size, TEST_IMAGE_MAX - *size)) > 0)
    {
        *size += (uint32_t)count;
    }

    vfs_close_all(&files);

    return image;
}

/* Loads into a process that is thrown away again. */
static int test_load(const uint8_t* image, uint32_t size)
{
    process_t* process = process_create("test");
    uintptr_t entry = 0;

    if (process == 0)
    {
        return PROGRAM_ERROR_NO_MEMORY;
    }

    int result = program_load(process, image, size, &entry);

    process_wait(process, 0);

    return result;
}

int test_program_memory(void)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    uint32_t size = 0;
    uint8_t* image = test_read_program(&size);
    process_t* process = process_create("test");
    uintptr_t entry = 0;

    /* Code is read-only for the program; its data page is not. */
    int ok = image != 0 && process != 0 && program_load(process, image, size, &entry) == 0 &&
             entry >= 0x00400000 && !process_memory_writable(process, entry, 1) &&
             process_memory_writable(process, 0x00401000, 1);

    if (process != 0)
    {
        process_wait(process, 0);
    }

    kfree(image);
    test_vfs_restore();

    return ok;
}

/* The field of the first program header inside the file. */
static test_segment_t* test_first_segment(uint8_t* image)
{
    return (test_segment_t*)(image + ((test_header_t*)image)->program_offset);
}

/*
 * The header of a 64-bit program, and nothing else: the 32-bit kernel
 * says it is one, the 64-bit kernel that it has no program in it.
 */
static int test_load_64bit_header(void)
{
    elf64_header_t header = {.magic = {0x7F, 'E', 'L', 'F'},
                             .file_class = ELF_CLASS_64,
                             .data = ELF_DATA_LITTLE,
                             .ident_version = ELF_VERSION,
                             .type = ELF_TYPE_EXEC,
                             .machine = ELF_MACHINE_X86_64,
                             .version = ELF_VERSION};
    int expected = ARCH_RUNS_64BIT_PROGRAMS ? PROGRAM_ERROR_NOT_PROGRAM : PROGRAM_ERROR_64BIT;

    return test_load((const uint8_t*)&header, sizeof(header)) == expected;
}

int test_program_refused(void)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    uint32_t size = 0;
    uint8_t* image = test_read_program(&size);
    uint8_t* copy = (uint8_t*)kmalloc(TEST_IMAGE_MAX);
    process_t* process = 0;

    int ok = image != 0 && copy != 0 &&
             program_start("/HELLO.TXT", &process) == PROGRAM_ERROR_NOT_PROGRAM &&
             program_start("/bin", &process) == PROGRAM_ERROR_NOT_PROGRAM &&
             program_start("/bin/missing", &process) == VFS_ERROR_NOT_FOUND && process == 0 &&
             test_load(image, size) == 0 && test_load_64bit_header();

    test_header_t* header = (test_header_t*)copy;

/* Each case damages one thing in a fresh copy of the good file. */
#define TEST_REFUSES(damage)                                         \
    do                                                               \
    {                                                                \
        if (ok)                                                      \
        {                                                            \
            memcpy(copy, image, size);                               \
            damage;                                                  \
            ok = test_load(copy, size) == PROGRAM_ERROR_NOT_PROGRAM; \
        }                                                            \
    } while (0)

    TEST_REFUSES(header->magic[0] = 0);
    TEST_REFUSES(header->file_class = TEST_OTHER_CLASS);
    TEST_REFUSES(header->machine = TEST_OTHER_MACHINE);
    TEST_REFUSES(header->type = 3); /* position independent */
    TEST_REFUSES(header->entry = KERNEL_TEST_ADDRESS);
    TEST_REFUSES(header->program_offset = size);
    TEST_REFUSES(test_first_segment(copy)->virtual_address = KERNEL_TEST_ADDRESS);
    TEST_REFUSES(test_first_segment(copy)->virtual_address = 0);
    TEST_REFUSES(test_first_segment(copy)->memory_size = 0xFFFFF000u);
    TEST_REFUSES(test_first_segment(copy)->file_size = test_first_segment(copy)->memory_size + 1);
    TEST_REFUSES(test_first_segment(copy)->offset = size);

#undef TEST_REFUSES

    ok = ok && test_load(image, sizeof(elf_header_t) - 1) == PROGRAM_ERROR_NOT_PROGRAM;

    kfree(copy);
    kfree(image);
    test_vfs_restore();

    return ok;
}

/* Whether the program output has a line that reads exactly `text`. */
static int test_console_has(const char* text)
{
    for (uint32_t i = 0; i < CONSOLE_LINES; ++i)
    {
        if (strcmp(console_line(i), text) == 0)
        {
            return 1;
        }
    }

    return 0;
}

/* Runs a build of user/libtest.c and checks what it did. */
static int test_library(const char* path)
{
    process_t* process = 0;
    uint32_t pages = memory_get_free_pages();
    int code = 0;

    /* Its exit code is the number of the first check that failed, or 0. */
    int ok = program_start(path, &process) == 0 && process_wait(process, &code);

    if (ok && code != 0)
    {
        kprintf("libtest: %s: check %d failed\n", path, code);
    }

    /* The heap it grew went back with the process. */
    return ok && code == 0 && test_console_has(TEST_LIBRARY_LINE) &&
           memory_get_free_pages() == pages;
}

#if ARCH_RUNS_64BIT_PROGRAMS
/* A pointer above 4 GiB ends the program, though its low half is good. */
static int test_high_pointer(void)
{
    static const char arguments[] = "libtest\0high-pointer";
    process_t* process = 0;
    int code = 0;

    return program_start_args(TEST_LIBRARY, arguments, 2, sizeof(arguments), &process) == 0 &&
           process_wait(process, &code) && PROCESS_FAULTED(code);
}

/* 32-bit programs, with their data and their library, run as before. */
static int test_narrow_programs(void)
{
    process_t* process = 0;
    int code = 0;

    return program_start(TEST_PROGRAM_32, &process) == 0 && process_wait(process, &code) &&
           code == TEST_EXIT_OK && test_library(TEST_LIBRARY_32);
}
#endif

int test_program_library(void)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    int ok = test_library(TEST_LIBRARY);

#if ARCH_RUNS_64BIT_PROGRAMS
    ok = ok && test_high_pointer() && test_narrow_programs();
#endif

    test_vfs_restore();

    return ok;
}
