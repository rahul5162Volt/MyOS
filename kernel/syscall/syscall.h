#ifndef SYSCALL_H
#define SYSCALL_H

#include "arch.h"
#include "syscall_numbers.h"

/*
 * Called from the int 0x80 stub in isr.asm with interrupts off. Writes
 * the result with arch_syscall_set_result().
 */
void syscall_dispatch(exception_frame_t* frame);

#endif
