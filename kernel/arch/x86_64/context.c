#include "arch.h"

/* switch.asm */
extern void thread_trampoline(void);

uintptr_t arch_context_create(void* stack, size_t size)
{
    /*
     * Build the stack context_switch expects to pop: r15, r14, r13,
     * r12, rbx, rbp and the return address (thread_trampoline), which
     * leaves the stack pointer aligned to 16 as a call needs.
     */
    uint64_t* top = (uint64_t*)(((uintptr_t)stack + size) & ~(uintptr_t)15);

    *--top = (uintptr_t)thread_trampoline;

    for (unsigned i = 0; i < 6; ++i)
    {
        *--top = 0;
    }

    return (uintptr_t)top;
}
