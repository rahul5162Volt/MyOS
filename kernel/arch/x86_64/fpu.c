#include "fpu.h"

#include "string.h"

/* Every 64-bit processor has x87, SSE and FXSAVE. */

#define CR0_MP (1ull << 1) /* WAIT honors CR0.TS */
#define CR0_EM (1ull << 2) /* no unit: every instruction faults */
#define CR0_TS (1ull << 3) /* task switched: the next instruction faults */
#define CR0_NE (1ull << 5) /* errors arrive as exception 16, not IRQ13 */

#define CR4_OSFXSR     (1ull << 9)  /* FXSAVE and SSE may be used */
#define CR4_OSXMMEXCPT (1ull << 10) /* SSE errors arrive as exception 19 */

#define MXCSR_DEFAULT 0x1F80u /* all SSE exceptions masked, round to nearest */

/* Where the register values (x87 and XMM0-15) sit in what FXSAVE writes. */
#define FXSAVE_REGISTERS_START 32
#define FXSAVE_REGISTERS_END   416

static fpu_state_t fpu_default_state;

void fpu_initialize(void)
{
    uint64_t cr0;
    uint64_t cr4;
    uint32_t mxcsr = MXCSR_DEFAULT;

    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 = (cr0 & ~(CR0_EM | CR0_TS)) | CR0_MP | CR0_NE;
    __asm__ volatile("mov %0, %%cr0" : : "r"(cr0));

    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= CR4_OSFXSR | CR4_OSXMMEXCPT;
    __asm__ volatile("mov %0, %%cr4" : : "r"(cr4));

    __asm__ volatile("fninit");
    __asm__ volatile("ldmxcsr %0" : : "m"(mxcsr));

    fpu_save(&fpu_default_state);

    /* Whatever the firmware left in the registers is not passed on. */
    memset(fpu_default_state.bytes + FXSAVE_REGISTERS_START, 0,
           FXSAVE_REGISTERS_END - FXSAVE_REGISTERS_START);
    fpu_restore(&fpu_default_state);
}

int fpu_has_sse(void)
{
    return 1;
}

void fpu_reset_state(fpu_state_t* state)
{
    memcpy(state, &fpu_default_state, sizeof(*state));
}

void fpu_save(fpu_state_t* state)
{
    __asm__ volatile("fxsave64 %0" : "=m"(*state));
}

void fpu_restore(const fpu_state_t* state)
{
    __asm__ volatile("fxrstor64 %0" : : "m"(*state));
}
