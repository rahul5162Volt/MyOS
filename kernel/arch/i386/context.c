#include "arch.h"

/* switch.asm */
extern void thread_trampoline(void);

uintptr_t arch_context_create(void* stack, size_t size)
{
    /*
     * Build the stack context_switch expects to pop:
     *   edi, esi, ebx, ebp, return address (thread_trampoline)
     */
    uint32_t* top = (uint32_t*)((uint8_t*)stack + size);

    *--top = (uint32_t)(uintptr_t)thread_trampoline;
    *--top = 0; /* ebp */
    *--top = 0; /* ebx */
    *--top = 0; /* esi */
    *--top = 0; /* edi */

    return (uintptr_t)top;
}
