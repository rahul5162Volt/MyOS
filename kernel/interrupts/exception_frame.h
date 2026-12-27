#ifndef EXCEPTION_FRAME_H
#define EXCEPTION_FRAME_H

#include <stdint.h>

/* What isr.asm leaves on the stack, lowest address first. */
typedef struct
{
    uint32_t gs;
    uint32_t fs;
    uint32_t es;
    uint32_t ds;

    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t esp;

    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;

    uint32_t vector;
    uint32_t error_code;

    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;

    /* Pushed only when the interrupted code ran in ring 3. */
    uint32_t user_esp;
    uint32_t user_ss;
} exception_frame_t;

#endif
