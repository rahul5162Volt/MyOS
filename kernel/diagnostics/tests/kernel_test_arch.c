#include "kernel_test_arch.h"

#include <stdint.h>

#include "arch.h"
#include "heap.h"
#include "string.h"
#include "sched/thread.h"

/*
 * A made-up frame, filled through its i386 field names: a 64-bit kernel
 * will need its own version of this part.
 */
int test_arch_frames(void)
{
    exception_frame_t frame;

    memset(&frame, 0, sizeof(frame));
    frame.vector = 14;
    frame.eip = 0x00401000;
    frame.cs = 0x1B;
    frame.eax = 7;
    frame.ebx = 11;
    frame.ecx = 22;
    frame.edx = 33;

    int read = arch_frame_vector(&frame) == 14 && arch_frame_instruction(&frame) == 0x00401000 &&
               arch_frame_from_user(&frame) && arch_syscall_number(&frame) == 7 &&
               arch_syscall_argument(&frame, 0) == 11 && arch_syscall_argument(&frame, 1) == 22 &&
               arch_syscall_argument(&frame, 2) == 33 && arch_syscall_argument(&frame, 3) == 0;

    frame.cs = 0x08;
    arch_syscall_set_result(&frame, 0xFFFFFFFFu);

    return read && !arch_frame_from_user(&frame) && frame.eax == 0xFFFFFFFFu;
}

/* A new context must lie at the top of the stack it was given, and nowhere else. */
int test_arch_context(void)
{
    uint8_t* stack = kmalloc(THREAD_STACK_SIZE);

    if (stack == 0)
    {
        return 0;
    }

    memset(stack, 0xA5, THREAD_STACK_SIZE);

    uintptr_t top = (uintptr_t)stack + THREAD_STACK_SIZE;
    uintptr_t pointer = arch_context_create(stack, THREAD_STACK_SIZE);
    int inside = pointer > (uintptr_t)stack && pointer < top && pointer % sizeof(uintptr_t) == 0;

    int untouched = 1;

    for (uint32_t i = 0; inside && i < pointer - (uintptr_t)stack; ++i)
    {
        untouched = untouched && stack[i] == 0xA5;
    }

    kfree(stack);

    return inside && untouched;
}
