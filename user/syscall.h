#ifndef USER_SYSCALL_H
#define USER_SYSCALL_H

/* System calls for programs; what each does is in syscall_numbers.h. */

#include <stdint.h>

#include "syscall/syscall_numbers.h"

static inline int32_t syscall3(uint32_t number, uint32_t first, uint32_t second, uint32_t third)
{
    int32_t result;

    __asm__ volatile("int $0x80"
                     : "=a"(result)
                     : "a"(number), "b"(first), "c"(second), "d"(third)
                     : "memory");

    return result;
}

static inline int32_t sys_write(const char* text, uint32_t length)
{
    return syscall3(SYSCALL_WRITE, (uint32_t)text, length, 0);
}

static inline void sys_sleep(uint32_t milliseconds)
{
    syscall3(SYSCALL_SLEEP, milliseconds, 0, 0);
}

#endif
