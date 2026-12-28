#ifndef ARCH_H
#define ARCH_H

/*
 * What the rest of the kernel asks of the processor. kernel/arch/<name>/
 * implements it, one folder per kernel; x86_64 doesn't have this part yet.
 *
 * The other shared headers implemented there: paging.h, fpu.h and idt.h.
 * That folder also provides cpu.h (interrupt flag, halt), vm_layout.h
 * (kernel addresses) and exception_frame.h (what an interrupt saves;
 * read it only through the functions below).
 */

#include <stddef.h>
#include <stdint.h>

#include "exception_frame.h"

/* --- Startup ------------------------------------------------------- */

/* Loads the kernel's own segment tables. */
void arch_initialize(uintptr_t kernel_stack_top);

/* --- Threads ------------------------------------------------------- */

/* The stack the processor switches to when a program is interrupted. */
void arch_set_kernel_stack(uintptr_t kernel_stack_top);

/*
 * Prepares a new kernel stack so that the first context_switch() to the
 * returned stack pointer runs thread_start(), with interrupts on.
 */
uintptr_t arch_context_create(void* stack, size_t size);

/*
 * Saves the running context, stores its stack pointer in
 * *old_stack_pointer and resumes the one at new_stack_pointer. Call
 * with interrupts off.
 */
void context_switch(uintptr_t* old_stack_pointer, uintptr_t new_stack_pointer);

/* The scheduler's: the first code of every new thread. */
void thread_start(void);

/* --- Programs ------------------------------------------------------ */

/*
 * Starts user mode at `entry` with the stack pointer at `stack_top`
 * (both in the current address space), interrupts on, no I/O port
 * access and every other register zero. The only ways back are
 * interrupts and faults.
 */
void cpu_enter_user_mode(uintptr_t entry, uintptr_t stack_top, int wide) __attribute__((noreturn));

/* --- Interrupts, exceptions and system calls ----------------------- */

uint32_t arch_frame_vector(const exception_frame_t* frame);
int arch_frame_from_user(const exception_frame_t* frame);
uintptr_t arch_frame_instruction(const exception_frame_t* frame);

/* The address of the last page fault. */
uintptr_t arch_fault_address(void);

/* Every register, on the serial port and on the screen. */
void arch_exception_log(const exception_frame_t* frame, const char* name, uintptr_t fault);
void arch_exception_draw(const exception_frame_t* frame, const char* name, uintptr_t fault);

/* A system call's number, its arguments (0 to 2) and its result. */
uintptr_t arch_syscall_number(const exception_frame_t* frame);
uintptr_t arch_syscall_argument(const exception_frame_t* frame, unsigned index);
void arch_syscall_set_result(exception_frame_t* frame, uintptr_t result);

#endif
