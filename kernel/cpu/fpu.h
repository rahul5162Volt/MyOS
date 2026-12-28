#ifndef FPU_H
#define FPU_H

/*
 * The floating-point registers (x87, MMX and SSE). Only programs use
 * them: the kernel is built without, so they change hands when the
 * scheduler switches threads and nowhere else.
 */

#include <stdint.h>

/* What FXSAVE writes; the older FNSAVE needs less. */
typedef struct
{
    uint8_t bytes[512];
} __attribute__((aligned(16))) fpu_state_t;

/* Turns the unit on and records the state new threads start with. */
void fpu_initialize(void);

int fpu_has_sse(void);

/* Gives `state` the registers of a thread that has not used them. */
void fpu_reset_state(fpu_state_t* state);

/* May leave the registers cleared: follow with fpu_restore(). */
void fpu_save(fpu_state_t* state);
void fpu_restore(const fpu_state_t* state);

#endif
