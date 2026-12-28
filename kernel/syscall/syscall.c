#include "syscall.h"

#include <stdint.h>

#include "console/console.h"
#include "interrupts/exception_vectors.h"
#include "keyboard.h"
#include "kprintf.h"
#include "process/process.h"
#include "rtc.h"
#include "sched/thread.h"
#include "time/timer.h"
#include "vfs.h"

/*
 * Interrupts stay off for the whole call, so every call has to be
 * short or give up the CPU (sleep, yield, read_key and exit switch
 * threads). File calls poll the disk; their size limit keeps them short.
 * With interrupts off a thread can't be killed halfway through one,
 * unless it has to wait for the disk.
 */

/*
 * A program that hands the kernel memory it doesn't own is broken or
 * hostile: it ends the way it would have if it had touched it itself.
 */
static void syscall_bad_pointer(uint32_t address) __attribute__((noreturn));

static void syscall_bad_pointer(uint32_t address)
{
    kprintf("user fault: pid %u: bad system call pointer %08x: process ended\n",
            (unsigned)process_current()->pid, (unsigned)address);

    process_exit(PROCESS_EXIT_FAULT(EXCEPTION_PAGE_FAULT));
}

static int32_t syscall_write(uint32_t address, uint32_t length)
{
    char text[SYSCALL_WRITE_MAX];

    if (length > SYSCALL_WRITE_MAX)
    {
        length = SYSCALL_WRITE_MAX;
    }

    /* Never read through the program's pointer: it could be anything. */
    if (!process_read_memory(process_current(), address, text, length))
    {
        syscall_bad_pointer(address);
    }

    console_write(process_current()->pid, text, length);

    return (int32_t)length;
}

/* Sleeps until there is a key event. */
static uint32_t syscall_read_key(void)
{
    key_event_t event;

    keyboard_read_event(&event);

    return (uint32_t)event.code | ((uint32_t)event.flags << 8) |
           ((uint32_t)(uint8_t)event.ascii << 16);
}

static uint32_t syscall_time(void)
{
    rtc_time_t now;

    return rtc_read(&now) ? rtc_unix_seconds(&now) : 0;
}

/*
 * Copies a path from the program. Returns 0, or VFS_ERROR_BAD_PATH if
 * it is too long.
 */
static int syscall_path(uint32_t address, char* path)
{
    for (uint32_t i = 0; i < VFS_PATH_MAX; ++i)
    {
        if (!process_read_memory(process_current(), address + i, &path[i], 1))
        {
            syscall_bad_pointer(address + i);
        }

        if (path[i] == '\0')
        {
            return 0;
        }
    }

    return VFS_ERROR_BAD_PATH;
}

/* Hands a result to the program. */
static void syscall_copy_out(uint32_t address, const void* data, uint32_t size)
{
    if (!process_copy_to(process_current(), address, data, size))
    {
        syscall_bad_pointer(address);
    }
}

static int32_t syscall_file_write(int handle, uint32_t address, uint32_t size)
{
    uint8_t data[SYSCALL_FILE_WRITE_MAX];

    if (size > SYSCALL_FILE_WRITE_MAX)
    {
        size = SYSCALL_FILE_WRITE_MAX;
    }

    if (!process_read_memory(process_current(), address, data, size))
    {
        syscall_bad_pointer(address);
    }

    return vfs_write(&process_current()->files, handle, data, size);
}

static int syscall_create(uint32_t path_address)
{
    char path[VFS_PATH_MAX];
    int error = syscall_path(path_address, path);

    return error != 0 ? error : vfs_create(&process_current()->files, path);
}

static int syscall_delete(uint32_t path_address)
{
    char path[VFS_PATH_MAX];
    int error = syscall_path(path_address, path);

    return error != 0 ? error : vfs_delete(path);
}

static int syscall_open(uint32_t path_address)
{
    char path[VFS_PATH_MAX];
    int error = syscall_path(path_address, path);

    return error != 0 ? error : vfs_open(&process_current()->files, path);
}

static int32_t syscall_read(int handle, uint32_t address, uint32_t size)
{
    uint8_t data[SYSCALL_READ_MAX];

    if (size > SYSCALL_READ_MAX)
    {
        size = SYSCALL_READ_MAX;
    }

    /* Checked first, so a bad buffer doesn't move the position. */
    if (!process_memory_writable(process_current(), address, size))
    {
        syscall_bad_pointer(address);
    }

    int32_t result = vfs_read(&process_current()->files, handle, data, size);

    if (result > 0)
    {
        syscall_copy_out(address, data, (uint32_t)result);
    }

    return result;
}

static int syscall_stat(uint32_t path_address, uint32_t stat_address)
{
    char path[VFS_PATH_MAX];
    vfs_stat_t stat;
    int error = syscall_path(path_address, path);

    if (error == 0)
    {
        error = vfs_stat(path, &stat);
    }

    if (error == 0)
    {
        syscall_copy_out(stat_address, &stat, sizeof(stat));
    }

    return error;
}

static int syscall_read_dir(int handle, uint32_t address)
{
    vfs_dir_entry_t entry;
    int result = vfs_read_dir(&process_current()->files, handle, &entry);

    if (result == 1)
    {
        syscall_copy_out(address, &entry, sizeof(entry));
    }

    return result;
}

static int32_t syscall_sbrk(uint32_t bytes)
{
    uint32_t previous = process_grow_heap(process_current(), bytes);

    return previous != 0 ? (int32_t)previous : SYSCALL_ERROR_NO_MEMORY;
}

void syscall_dispatch(exception_frame_t* frame)
{
    /* For programs only: kernel code calls the functions directly. */
    if ((frame->cs & 3) != 3 || process_current() == 0)
    {
        frame->eax = (uint32_t)SYSCALL_ERROR_UNKNOWN_CALL;
        return;
    }

    uint32_t result = 0;

    switch (frame->eax)
    {
        case SYSCALL_EXIT:
            /* Kept to 8 bits so it can't pose as PROCESS_EXIT_FAULT. */
            process_exit((int)(frame->ebx & 0xFF));

        case SYSCALL_WRITE:
            result = (uint32_t)syscall_write(frame->ebx, frame->ecx);
            break;

        case SYSCALL_SLEEP:
            timer_sleep_ms(frame->ebx);
            break;

        case SYSCALL_GETPID:
            result = process_current()->pid;
            break;

        case SYSCALL_YIELD:
            thread_yield();
            break;

        case SYSCALL_UPTIME:
            result = (uint32_t)timer_uptime_ms();
            break;

        case SYSCALL_READ_KEY:
            result = syscall_read_key();
            break;

        case SYSCALL_TIME:
            result = syscall_time();
            break;

        case SYSCALL_OPEN:
            result = (uint32_t)syscall_open(frame->ebx);
            break;

        case SYSCALL_READ:
            result = (uint32_t)syscall_read((int)frame->ebx, frame->ecx, frame->edx);
            break;

        case SYSCALL_CLOSE:
            result = (uint32_t)vfs_close(&process_current()->files, (int)frame->ebx);
            break;

        case SYSCALL_STAT:
            result = (uint32_t)syscall_stat(frame->ebx, frame->ecx);
            break;

        case SYSCALL_READ_DIR:
            result = (uint32_t)syscall_read_dir((int)frame->ebx, frame->ecx);
            break;

        case SYSCALL_CREATE:
            result = (uint32_t)syscall_create(frame->ebx);
            break;

        case SYSCALL_FILE_WRITE:
            result = (uint32_t)syscall_file_write((int)frame->ebx, frame->ecx, frame->edx);
            break;

        case SYSCALL_DELETE:
            result = (uint32_t)syscall_delete(frame->ebx);
            break;

        case SYSCALL_SBRK:
            result = (uint32_t)syscall_sbrk(frame->ebx);
            break;

        default:
            result = (uint32_t)SYSCALL_ERROR_UNKNOWN_CALL;
            break;
    }

    frame->eax = result;
}
