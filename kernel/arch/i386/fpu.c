#include "fpu.h"

#include <cpuid.h>

#include "string.h"

#define CR0_MP (1u << 1) /* WAIT honors CR0.TS */
#define CR0_EM (1u << 2) /* no unit: every instruction faults */
#define CR0_TS (1u << 3) /* task switched: the next instruction faults */
#define CR0_NE (1u << 5) /* errors arrive as exception 16, not IRQ13 */

#define CR4_OSFXSR     (1u << 9)  /* FXSAVE and SSE may be used */
#define CR4_OSXMMEXCPT (1u << 10) /* SSE errors arrive as exception 19 */

#define CPUID_FEATURE_FXSR (1u << 24)
#define CPUID_FEATURE_SSE  (1u << 25)

#define MXCSR_DEFAULT 0x1F80u /* all SSE exceptions masked, round to nearest */

/* Where the register values sit in each saved format. */
#define FXSAVE_REGISTERS_START 32
#define FXSAVE_REGISTERS_END   288
#define FNSAVE_REGISTERS_START 28
#define FNSAVE_REGISTERS_END   108

static fpu_state_t fpu_default_state;
static int fpu_fxsr;
static int fpu_sse;

static void fpu_detect(void)
{
    /* __get_cpuid wants unsigned int; uint32_t is unsigned long on i686-elf. */
    unsigned int a;
    unsigned int b;
    unsigned int c;
    unsigned int d;

    if (__get_cpuid(1, &a, &b, &c, &d))
    {
        fpu_fxsr = (d & CPUID_FEATURE_FXSR) != 0;
        fpu_sse = fpu_fxsr && (d & CPUID_FEATURE_SSE) != 0;
    }
}

void fpu_initialize(void)
{
    uint32_t cr0;
    uint32_t cr4;

    fpu_detect();

    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 = (cr0 & ~(uint32_t)(CR0_EM | CR0_TS)) | CR0_MP | CR0_NE;
    __asm__ volatile("mov %0, %%cr0" : : "r"(cr0));

    if (fpu_fxsr)
    {
        __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
        cr4 |= CR4_OSFXSR | (fpu_sse ? CR4_OSXMMEXCPT : 0);
        __asm__ volatile("mov %0, %%cr4" : : "r"(cr4));
    }

    __asm__ volatile("fninit");

    if (fpu_sse)
    {
        uint32_t mxcsr = MXCSR_DEFAULT;

        __asm__ volatile("ldmxcsr %0" : : "m"(mxcsr));
    }

    fpu_save(&fpu_default_state);

    /* Whatever the firmware left in the registers is not passed on. */
    uint32_t start = fpu_fxsr ? FXSAVE_REGISTERS_START : FNSAVE_REGISTERS_START;
    uint32_t end = fpu_fxsr ? FXSAVE_REGISTERS_END : FNSAVE_REGISTERS_END;

    memset(fpu_default_state.bytes + start, 0, end - start);
    fpu_restore(&fpu_default_state);
}

int fpu_has_sse(void)
{
    return fpu_sse;
}

void fpu_reset_state(fpu_state_t* state)
{
    memcpy(state, &fpu_default_state, sizeof(*state));
}

void fpu_save(fpu_state_t* state)
{
    if (fpu_fxsr)
    {
        __asm__ volatile("fxsave %0" : "=m"(*state));
    }
    else
    {
        __asm__ volatile("fnsave %0" : "=m"(*state));
    }
}

void fpu_restore(const fpu_state_t* state)
{
    if (fpu_fxsr)
    {
        __asm__ volatile("fxrstor %0" : : "m"(*state));
    }
    else
    {
        __asm__ volatile("frstor %0" : : "m"(*state));
    }
}
