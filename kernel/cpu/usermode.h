#ifndef USERMODE_H
#define USERMODE_H

#include <stdint.h>

/*
 * Drops to ring 3 at `entry` with the stack pointer at `stack_top`
 * (both in the current address space), interrupts on, no I/O port
 * access and every other register zero. The only ways back are
 * interrupts and faults, which arrive on the stack the TSS names.
 */
void cpu_enter_user_mode(uint32_t entry, uint32_t stack_top)
    __attribute__((noreturn));

#endif
