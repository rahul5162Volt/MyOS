#include "arch.h"

uint32_t arch_frame_vector(const exception_frame_t* frame)
{
    return frame->vector;
}

int arch_frame_from_user(const exception_frame_t* frame)
{
    return (frame->cs & 3) == 3;
}

uintptr_t arch_frame_instruction(const exception_frame_t* frame)
{
    return frame->rip;
}

uintptr_t arch_fault_address(void)
{
    uintptr_t value;

    __asm__ volatile("mov %%cr2, %0" : "=r"(value));

    return value;
}

uintptr_t arch_syscall_number(const exception_frame_t* frame)
{
    return frame->rax;
}

uintptr_t arch_syscall_argument(const exception_frame_t* frame, unsigned index)
{
    switch (index)
    {
        case 0:
            return frame->rbx;
        case 1:
            return frame->rcx;
        case 2:
            return frame->rdx;
        default:
            return 0;
    }
}

void arch_syscall_set_result(exception_frame_t* frame, uintptr_t result)
{
    frame->rax = result;
}
