#include "syscall.h"

#include <stdint.h>

#include "console/console.h"
#include "interrupts/exception_vectors.h"
#include "kprintf.h"
#include "process/process.h"
#include "sched/thread.h"
#include "time/timer.h"

/*
 * Interrupts stay off for the whole call, so every call has to be
 * short or give up the CPU (sleep, yield and exit switch threads).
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

    console_write(text, length);

    return (int32_t)length;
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

        default:
            result = (uint32_t)SYSCALL_ERROR_UNKNOWN_CALL;
            break;
    }

    frame->eax = result;
}
