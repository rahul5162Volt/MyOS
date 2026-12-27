#ifndef SYSCALL_H
#define SYSCALL_H

#include "interrupts/exception_frame.h"
#include "syscall_numbers.h"

/*
 * Called from the int 0x80 stub in isr.asm with interrupts off. Writes
 * the result into frame->eax.
 */
void syscall_dispatch(exception_frame_t* frame);

#endif
