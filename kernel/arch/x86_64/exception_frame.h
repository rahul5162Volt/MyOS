#ifndef EXCEPTION_FRAME_H
#define EXCEPTION_FRAME_H

#include <stdint.h>

/* What isr.asm leaves on the stack, lowest address first. */
typedef struct
{
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;

    uint64_t vector;
    uint64_t error_code;

    /* Pushed by the processor, in ring 0 too. */
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
} exception_frame_t;

#endif
