#ifndef USER_SYSCALL_H
#define USER_SYSCALL_H

/* System calls for programs; what each does is in syscall_numbers.h. */

#include <stdint.h>

#include "syscall/syscall_numbers.h"

/* The arguments are as wide as a pointer: 32 or 64 bits. */
static inline int32_t syscall3(uint32_t number, uintptr_t first, uintptr_t second, uintptr_t third)
{
    int32_t result;

    __asm__ volatile("int $0x80"
                     : "=a"(result)
                     : "a"(number), "b"(first), "c"(second), "d"(third)
                     : "memory");

    return result;
}

static inline void sys_exit(int code) __attribute__((noreturn));

static inline void sys_exit(int code)
{
    syscall3(SYSCALL_EXIT, (uint32_t)code, 0, 0);
    __builtin_unreachable();
}

static inline int32_t sys_write(const char* text, uint32_t length)
{
    return syscall3(SYSCALL_WRITE, (uintptr_t)text, length, 0);
}

static inline void sys_sleep(uint32_t milliseconds)
{
    syscall3(SYSCALL_SLEEP, milliseconds, 0, 0);
}

static inline uint32_t sys_getpid(void)
{
    return (uint32_t)syscall3(SYSCALL_GETPID, 0, 0, 0);
}

static inline void sys_yield(void)
{
    syscall3(SYSCALL_YIELD, 0, 0, 0);
}

static inline uint32_t sys_uptime(void)
{
    return (uint32_t)syscall3(SYSCALL_UPTIME, 0, 0, 0);
}

static inline uint32_t sys_read_key(void)
{
    return (uint32_t)syscall3(SYSCALL_READ_KEY, 0, 0, 0);
}

static inline uint32_t sys_time(void)
{
    return (uint32_t)syscall3(SYSCALL_TIME, 0, 0, 0);
}

static inline int32_t sys_open(const char* path)
{
    return syscall3(SYSCALL_OPEN, (uintptr_t)path, 0, 0);
}

static inline int32_t sys_read(int handle, void* buffer, uint32_t size)
{
    return syscall3(SYSCALL_READ, (uint32_t)handle, (uintptr_t)buffer, size);
}

static inline int32_t sys_close(int handle)
{
    return syscall3(SYSCALL_CLOSE, (uint32_t)handle, 0, 0);
}

static inline int32_t sys_stat(const char* path, vfs_stat_t* stat)
{
    return syscall3(SYSCALL_STAT, (uintptr_t)path, (uintptr_t)stat, 0);
}

static inline int32_t sys_read_dir(int handle, vfs_dir_entry_t* entry)
{
    return syscall3(SYSCALL_READ_DIR, (uint32_t)handle, (uintptr_t)entry, 0);
}

static inline int32_t sys_create(const char* path)
{
    return syscall3(SYSCALL_CREATE, (uintptr_t)path, 0, 0);
}

static inline int32_t sys_file_write(int handle, const void* buffer, uint32_t size)
{
    return syscall3(SYSCALL_FILE_WRITE, (uint32_t)handle, (uintptr_t)buffer, size);
}

static inline int32_t sys_delete(const char* path)
{
    return syscall3(SYSCALL_DELETE, (uintptr_t)path, 0, 0);
}

static inline int32_t sys_mkdir(const char* path)
{
    return syscall3(SYSCALL_MKDIR, (uintptr_t)path, 0, 0);
}

static inline int32_t sys_rename(const char* from, const char* to)
{
    return syscall3(SYSCALL_RENAME, (uintptr_t)from, (uintptr_t)to, 0);
}

static inline int32_t sys_sbrk(uint32_t bytes)
{
    return syscall3(SYSCALL_SBRK, bytes, 0, 0);
}

static inline int32_t sys_run(const char* path, char* const* argv, int* exit_code)
{
    return syscall3(SYSCALL_RUN, (uintptr_t)path, (uintptr_t)argv, (uintptr_t)exit_code);
}

static inline int32_t sys_process_info(uint32_t index, process_info_t* info)
{
    return syscall3(SYSCALL_PROCESS_INFO, index, (uintptr_t)info, 0);
}

static inline int32_t sys_memory_info(memory_info_t* info)
{
    return syscall3(SYSCALL_MEMORY_INFO, (uintptr_t)info, 0, 0);
}

static inline void sys_clear(void)
{
    syscall3(SYSCALL_CLEAR, 0, 0, 0);
}

static inline void sys_draw_rect(uint32_t position, uint32_t size, uint32_t color)
{
    syscall3(SYSCALL_DRAW_RECT, position, size, color);
}

static inline void sys_draw_text(uint32_t position, const char* text, uint32_t color,
                                 uint32_t scale)
{
    syscall3(SYSCALL_DRAW_TEXT, position, (uintptr_t)text, (color & 0x00FFFFFF) | (scale << 24));
}

static inline uint32_t sys_wait_key(uint32_t milliseconds)
{
    return (uint32_t)syscall3(SYSCALL_WAIT_KEY, milliseconds, 0, 0);
}

static inline int32_t sys_system_info(system_info_t* info)
{
    return syscall3(SYSCALL_SYSTEM_INFO, (uintptr_t)info, 0, 0);
}

static inline int32_t sys_screen_map(screen_map_t* screen)
{
    return syscall3(SYSCALL_SCREEN_MAP, (uintptr_t)screen, 0, 0);
}

static inline int32_t sys_wait_mouse(mouse_info_t* mouse, uint32_t milliseconds)
{
    return syscall3(SYSCALL_WAIT_MOUSE, (uintptr_t)mouse, milliseconds, 0);
}

static inline int32_t sys_window_start(const char* path, char* const* argv, uint32_t size)
{
    return syscall3(SYSCALL_WINDOW_START, (uintptr_t)path, (uintptr_t)argv, size);
}

static inline int32_t sys_window_read(int id, window_event_t* event)
{
    return syscall3(SYSCALL_WINDOW_READ, (uint32_t)id, (uintptr_t)event, 0);
}

static inline int32_t sys_window_key(int id, uint32_t key)
{
    return syscall3(SYSCALL_WINDOW_KEY, (uint32_t)id, key, 0);
}

static inline int32_t sys_window_close(int id)
{
    return syscall3(SYSCALL_WINDOW_CLOSE, (uint32_t)id, 0, 0);
}

static inline void sys_reboot(void)
{
    syscall3(SYSCALL_REBOOT, 0, 0, 0);
}

#endif
