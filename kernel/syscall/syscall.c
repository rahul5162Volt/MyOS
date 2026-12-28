#include "syscall.h"

#include <stdint.h>

#include "console/app_window.h"
#include "console/console.h"
#include "console/screen.h"
#include "cpu/reboot.h"
#include "font.h"
#include "framebuffer.h"
#include "interrupts/exception_vectors.h"
#include "keyboard.h"
#include "kprintf.h"
#include "memory.h"
#include "mouse.h"
#include "process/process.h"
#include "process/program.h"
#include "rtc.h"
#include "sched/thread.h"
#include "string.h"
#include "time/timer.h"
#include "vfs.h"
#include "video_info.h"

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
static void syscall_bad_pointer(uintptr_t address) __attribute__((noreturn));

static void syscall_bad_pointer(uintptr_t address)
{
    kprintf("user fault: pid %u: bad system call pointer %08llx: process ended\n",
            (unsigned)process_current()->pid, (unsigned long long)address);

    process_exit(PROCESS_EXIT_FAULT(EXCEPTION_PAGE_FAULT));
}

static int32_t syscall_write(uintptr_t address, uint32_t length)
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

    if (process_current()->window != 0)
    {
        app_window_print(process_current()->window, text, length);
    }
    else
    {
        console_write(process_current()->pid, text, length);
    }

    return (int32_t)length;
}

static uint32_t syscall_pack_key(key_event_t event)
{
    return (uint32_t)event.code | ((uint32_t)event.flags << 8) |
           ((uint32_t)(uint8_t)event.ascii << 16);
}

/* Sleeps until there is a key event. */
static uint32_t syscall_read_key(void)
{
    key_event_t event;

    if (process_current()->window != 0)
    {
        return app_window_wait_key(process_current()->window, UINT64_MAX);
    }

    keyboard_read_event(&event);

    return syscall_pack_key(event);
}

/* The timer tick a wait of `milliseconds` ends at. */
static uint64_t syscall_deadline(uint32_t milliseconds)
{
    /* Rounded up, so a short wait is not no wait. */
    return timer_ticks() + ((uint64_t)milliseconds * TIMER_HZ + 999) / 1000;
}

static uint32_t syscall_wait_key(uint32_t milliseconds)
{
    key_event_t event;

    if (process_current()->window != 0)
    {
        return app_window_wait_key(process_current()->window, syscall_deadline(milliseconds));
    }

    if (!keyboard_read_event_until(&event, syscall_deadline(milliseconds)))
    {
        return 0;
    }

    return syscall_pack_key(event);
}

static int syscall_wait_mouse(uintptr_t address, uint32_t milliseconds)
{
    mouse_event_t event;

    /* Checked first, so a bad pointer doesn't take an event. */
    if (!process_memory_writable(process_current(), address, sizeof(mouse_info_t)))
    {
        syscall_bad_pointer(address);
    }

    int moved = mouse_read_event_until(&event, syscall_deadline(milliseconds));

    if (!moved)
    {
        mouse_get_state(&event);
    }

    mouse_info_t info = {event.x, event.y, event.buttons};

    if (!process_copy_to(process_current(), address, &info, sizeof(info)))
    {
        syscall_bad_pointer(address);
    }

    return moved;
}

static void syscall_draw_rect(uint32_t position, uint32_t size, uint32_t color)
{
    if (process_current()->window != 0)
    {
        window_event_t event = {
            .kind = WINDOW_EVENT_RECT, .position = position, .size = size, .color = color};

        app_window_send(process_current()->window, &event);
        return;
    }

    if (screen_claim(process_current()->pid))
    {
        framebuffer_fill_rect((uint16_t)position, (uint16_t)(position >> 16), (uint16_t)size,
                              (uint16_t)(size >> 16), color);
    }
}

static void syscall_draw_text(uint32_t position, uintptr_t address, uint32_t style)
{
    char text[SYSCALL_DRAW_TEXT_MAX];
    uint32_t length = 0;

    while (length < sizeof(text) - 1)
    {
        if (!process_read_memory(process_current(), address + length, &text[length], 1))
        {
            syscall_bad_pointer(address + length);
        }

        if (text[length] == '\0')
        {
            break;
        }

        ++length;
    }

    text[length] = '\0';

    if (process_current()->window != 0)
    {
        window_event_t event = {.kind = WINDOW_EVENT_TEXT, .position = position, .color = style};

        memcpy(event.text, text, length + 1);
        app_window_send(process_current()->window, &event);
        return;
    }

    if (screen_claim(process_current()->pid))
    {
        font_draw_string_scaled((uint16_t)position, (uint16_t)(position >> 16), text,
                                style & 0x00FFFFFF, style >> 24 == 2 ? 2 : 1);
    }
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
static int syscall_path(uintptr_t address, char* path)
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
static void syscall_copy_out(uintptr_t address, const void* data, uint32_t size)
{
    if (!process_copy_to(process_current(), address, data, size))
    {
        syscall_bad_pointer(address);
    }
}

static void syscall_system_info(uintptr_t address)
{
    const video_info_t* video = (const video_info_t*)VIDEO_INFO_ADDRESS;
    system_info_t info = {video->width, video->height, scheduler_thread_count()};

    uint32_t window = process_current()->window;

    if (window != 0)
    {
        info.screen_width = app_window_size(window) & 0xFFFF;
        info.screen_height = app_window_size(window) >> 16;
    }

    syscall_copy_out(address, &info, sizeof(info));
}

static int syscall_screen_map(uintptr_t address)
{
    const video_info_t* video = (const video_info_t*)VIDEO_INFO_ADDRESS;
    process_t* process = process_current();

    /* Checked first, so a bad pointer doesn't take the screen. */
    if (!process_memory_writable(process, address, sizeof(screen_map_t)))
    {
        syscall_bad_pointer(address);
    }

    if (video->bpp != 32)
    {
        return SYSCALL_ERROR_NO_SCREEN;
    }

    /* The screen belongs to whoever runs the window. */
    if (process->window != 0 || !screen_hold(process->pid))
    {
        return SYSCALL_ERROR_BUSY;
    }

    if (!process_map_device(process, SYSCALL_SCREEN_BASE, video->framebuffer,
                            (uint32_t)video->pitch * video->height))
    {
        screen_release(process->pid);
        return SYSCALL_ERROR_NO_MEMORY;
    }

    screen_map_t screen = {SYSCALL_SCREEN_BASE + video->framebuffer % MEMORY_PAGE_SIZE,
                           video->width, video->height, video->pitch};

    syscall_copy_out(address, &screen, sizeof(screen));
    mouse_flush();

    return 0;
}

static int32_t syscall_file_write(int handle, uintptr_t address, uint32_t size)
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

static int syscall_create(uintptr_t path_address)
{
    char path[VFS_PATH_MAX];
    int error = syscall_path(path_address, path);

    return error != 0 ? error : vfs_create(&process_current()->files, path);
}

static int syscall_delete(uintptr_t path_address)
{
    char path[VFS_PATH_MAX];
    int error = syscall_path(path_address, path);

    return error != 0 ? error : vfs_delete(path);
}

static int syscall_mkdir(uintptr_t path_address)
{
    char path[VFS_PATH_MAX];
    int error = syscall_path(path_address, path);

    return error != 0 ? error : vfs_mkdir(path);
}

static int syscall_rename(uintptr_t from_address, uintptr_t to_address)
{
    char from[VFS_PATH_MAX];
    char to[VFS_PATH_MAX];
    int error = syscall_path(from_address, from);

    error = error != 0 ? error : syscall_path(to_address, to);

    return error != 0 ? error : vfs_rename(from, to);
}

static int syscall_open(uintptr_t path_address)
{
    char path[VFS_PATH_MAX];
    int error = syscall_path(path_address, path);

    return error != 0 ? error : vfs_open(&process_current()->files, path);
}

static int32_t syscall_read(int handle, uintptr_t address, uint32_t size)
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

static int syscall_stat(uintptr_t path_address, uintptr_t stat_address)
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

static int syscall_read_dir(int handle, uintptr_t address)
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

/*
 * Copies the program's argv into `block`, the strings one after another.
 * Returns how many there are, or PROGRAM_ERROR_ARGUMENTS.
 */
static int syscall_arguments(uintptr_t address, char* block, uint32_t* size)
{
    uint32_t used = 0;

    for (int count = 0;; ++count)
    {
        /* As wide as the caller's pointers; the low half comes first. */
        uint64_t pointer = 0;
        uint32_t width = process_current()->wide ? sizeof(uint64_t) : sizeof(uint32_t);

        if (!process_read_memory(process_current(), address + (uint32_t)count * width, &pointer,
                                 width))
        {
            syscall_bad_pointer(address);
        }

        uintptr_t text = (uintptr_t)pointer;

        if (text == 0)
        {
            *size = used;
            return count;
        }

        if (count == PROGRAM_ARGUMENTS_MAX)
        {
            return PROGRAM_ERROR_ARGUMENTS;
        }

        do
        {
            if (used == PROGRAM_ARGUMENT_BYTES_MAX)
            {
                return PROGRAM_ERROR_ARGUMENTS;
            }

            if (!process_read_memory(process_current(), text, &block[used], 1))
            {
                syscall_bad_pointer(text);
            }

            ++text;
        } while (block[used++] != '\0');
    }
}

/*
 * Starts the program a call names, with its arguments. Returns 0 or the
 * error the call gives back.
 */
static int syscall_start(uintptr_t path_address, uintptr_t argv_address, process_t** child)
{
    char path[VFS_PATH_MAX];
    char block[PROGRAM_ARGUMENT_BYTES_MAX];
    uint32_t size = 0;
    int error = syscall_path(path_address, path);

    if (error != 0)
    {
        return error;
    }

    int count = syscall_arguments(argv_address, block, &size);

    if (count < 0)
    {
        return count;
    }

    return program_start_args(path, block, (uint32_t)count, size, child);
}

static int syscall_run(uintptr_t path_address, uintptr_t argv_address, uintptr_t code_address)
{
    process_t* child = 0;
    int code = 0;

    /* Checked before the program runs, not after its work is done. */
    if (!process_memory_writable(process_current(), code_address, sizeof(code)))
    {
        syscall_bad_pointer(code_address);
    }

    int error = syscall_start(path_address, argv_address, &child);

    if (error != 0)
    {
        return error;
    }

    /* It has not run yet: interrupts are off. */
    child->window = process_current()->window;

    process_wait(child, &code);
    syscall_copy_out(code_address, &code, sizeof(code));

    return 0;
}

static int syscall_window_start(uintptr_t path_address, uintptr_t argv_address, uint32_t size)
{
    process_t* child = 0;
    int id = app_window_create(process_current()->pid, size);

    if (id < 0)
    {
        return id;
    }

    int error = syscall_start(path_address, argv_address, &child);

    if (error != 0)
    {
        app_window_discard(id);
        return error;
    }

    app_window_attach(id, child);

    return id;
}

static int syscall_window_read(int id, uintptr_t address)
{
    window_event_t event;

    /* Checked first, so a bad pointer doesn't take an event. */
    if (!process_memory_writable(process_current(), address, sizeof(event)))
    {
        syscall_bad_pointer(address);
    }

    int result = app_window_read(process_current()->pid, id, &event);

    if (result == 1)
    {
        syscall_copy_out(address, &event, sizeof(event));
    }

    return result;
}

/* A program whose window has been closed ends at its next call. */
static void syscall_end_if_closed(void)
{
    uint32_t window = process_current()->window;

    if (window != 0 && !app_window_open(window))
    {
        process_exit(0);
    }
}

static int syscall_process_info(uint32_t index, uintptr_t address)
{
    process_info_t info;

    if (!process_get_info(index, &info))
    {
        return 0;
    }

    syscall_copy_out(address, &info, sizeof(info));

    return 1;
}

static void syscall_memory_info(uintptr_t address)
{
    const uint32_t page_kb = MEMORY_PAGE_SIZE / 1024;
    memory_info_t info = {memory_get_total_pages() * page_kb, memory_get_free_pages() * page_kb};

    syscall_copy_out(address, &info, sizeof(info));
}

void syscall_dispatch(exception_frame_t* frame)
{
    /* For programs only: kernel code calls the functions directly. */
    if (!arch_frame_from_user(frame) || process_current() == 0)
    {
        arch_syscall_set_result(frame, (uint32_t)SYSCALL_ERROR_UNKNOWN_CALL);
        return;
    }

    uint32_t result = 0;

    syscall_end_if_closed();

    /* Pointers keep their full width; numbers are 32-bit. */
    uintptr_t first = arch_syscall_argument(frame, 0);
    uintptr_t second = arch_syscall_argument(frame, 1);
    uintptr_t third = arch_syscall_argument(frame, 2);

    switch (arch_syscall_number(frame))
    {
        case SYSCALL_EXIT:
            /* Kept to 8 bits so it can't pose as PROCESS_EXIT_FAULT. */
            process_exit((int)(first & 0xFF));

        case SYSCALL_WRITE:
            result = (uint32_t)syscall_write(first, (uint32_t)second);
            break;

        case SYSCALL_SLEEP:
            timer_sleep_ms((uint32_t)first);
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
            result = (uint32_t)syscall_open(first);
            break;

        case SYSCALL_READ:
            result = (uint32_t)syscall_read((int)first, second, (uint32_t)third);
            break;

        case SYSCALL_CLOSE:
            result = (uint32_t)vfs_close(&process_current()->files, (int)first);
            break;

        case SYSCALL_STAT:
            result = (uint32_t)syscall_stat(first, second);
            break;

        case SYSCALL_READ_DIR:
            result = (uint32_t)syscall_read_dir((int)first, second);
            break;

        case SYSCALL_CREATE:
            result = (uint32_t)syscall_create(first);
            break;

        case SYSCALL_FILE_WRITE:
            result = (uint32_t)syscall_file_write((int)first, second, (uint32_t)third);
            break;

        case SYSCALL_DELETE:
            result = (uint32_t)syscall_delete(first);
            break;

        case SYSCALL_MKDIR:
            result = (uint32_t)syscall_mkdir(first);
            break;

        case SYSCALL_RENAME:
            result = (uint32_t)syscall_rename(first, second);
            break;

        case SYSCALL_SBRK:
            result = (uint32_t)syscall_sbrk((uint32_t)first);
            break;

        case SYSCALL_RUN:
            result = (uint32_t)syscall_run(first, second, third);
            break;

        case SYSCALL_PROCESS_INFO:
            result = (uint32_t)syscall_process_info((uint32_t)first, second);
            break;

        case SYSCALL_MEMORY_INFO:
            syscall_memory_info(first);
            break;

        case SYSCALL_CLEAR:
            if (process_current()->window != 0)
            {
                window_event_t event = {.kind = WINDOW_EVENT_CLEAR};

                app_window_send(process_current()->window, &event);
            }
            else
            {
                console_clear();
            }

            break;

        case SYSCALL_REBOOT:
            cpu_reboot();

        case SYSCALL_DRAW_RECT:
            syscall_draw_rect((uint32_t)first, (uint32_t)second, (uint32_t)third);
            break;

        case SYSCALL_DRAW_TEXT:
            syscall_draw_text((uint32_t)first, second, (uint32_t)third);
            break;

        case SYSCALL_WAIT_KEY:
            result = syscall_wait_key((uint32_t)first);
            break;

        case SYSCALL_SYSTEM_INFO:
            syscall_system_info(first);
            break;

        case SYSCALL_SCREEN_MAP:
            result = (uint32_t)syscall_screen_map(first);
            break;

        case SYSCALL_WAIT_MOUSE:
            result = (uint32_t)syscall_wait_mouse(first, (uint32_t)second);
            break;

        case SYSCALL_WINDOW_START:
            result = (uint32_t)syscall_window_start(first, second, (uint32_t)third);
            break;

        case SYSCALL_WINDOW_READ:
            result = (uint32_t)syscall_window_read((int)first, second);
            break;

        case SYSCALL_WINDOW_KEY:
            result = (uint32_t)app_window_key(process_current()->pid, (int)first, (uint32_t)second);
            break;

        case SYSCALL_WINDOW_CLOSE:
            result = (uint32_t)app_window_close(process_current()->pid, (int)first);
            break;

        default:
            result = (uint32_t)SYSCALL_ERROR_UNKNOWN_CALL;
            break;
    }

    syscall_end_if_closed();

    arch_syscall_set_result(frame, result);
}
