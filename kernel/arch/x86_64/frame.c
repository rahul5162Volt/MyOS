#include "arch.h"
#include "gdt.h"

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
    return (uint32_t)frame->rax;
}

/*
 * A 64-bit program's registers count whole. For a 32-bit one only the
 * low halves do: the processor does not promise anything about the rest.
 */
uintptr_t arch_syscall_argument(const exception_frame_t* frame, unsigned index)
{
    uint64_t value;

    switch (index)
    {
        case 0:
            value = frame->rbx;
            break;
        case 1:
            value = frame->rcx;
            break;
        case 2:
            value = frame->rdx;
            break;
        default:
            return 0;
    }

    return frame->cs == GDT_USER_CODE_64_SELECTOR ? value : (uint32_t)value;
}

void arch_syscall_set_result(exception_frame_t* frame, uintptr_t result)
{
    frame->rax = result;
}
