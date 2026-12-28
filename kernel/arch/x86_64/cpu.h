#ifndef CPU_H
#define CPU_H

#include <stdint.h>

/* For the first log line: "MyOS <this>kernel starting". */
#define CPU_KERNEL_NAME "64-bit "

/*
 * Interrupt-flag helpers. On a single CPU, disabling interrupts is the
 * lock: nothing else can run until they are restored.
 *
 *   uint32_t flags = cpu_irq_save();
 *   ... critical section ...
 *   cpu_irq_restore(flags);
 */

static inline uint32_t cpu_irq_save(void)
{
    uint64_t flags;

    __asm__ volatile("pushf\n\t"
                     "pop %0\n\t"
                     "cli"
                     : "=r"(flags)
                     :
                     : "memory");

    return (uint32_t)flags;
}

static inline void cpu_irq_restore(uint32_t flags)
{
    if (flags & 0x200) /* IF was set */
    {
        __asm__ volatile("sti" ::: "memory");
    }
}

static inline int cpu_irqs_enabled(void)
{
    uint64_t flags;

    __asm__ volatile("pushf\n\tpop %0" : "=r"(flags));

    return (flags & 0x200) != 0;
}

/* The processor's cycle counter. It runs with interrupts off too. */
static inline uint64_t cpu_cycles(void)
{
    uint32_t low;
    uint32_t high;

    __asm__ volatile("rdtsc" : "=a"(low), "=d"(high));

    return ((uint64_t)high << 32) | low;
}

static inline void cpu_halt(void)
{
    __asm__ volatile("hlt");
}

static inline void cpu_interrupts_enable(void)
{
    __asm__ volatile("sti" ::: "memory");
}

static inline void cpu_interrupts_disable(void)
{
    __asm__ volatile("cli" ::: "memory");
}

/* Halts for good: after a panic or a fault in the kernel. */
static inline __attribute__((noreturn)) void cpu_stop(void)
{
    for (;;)
    {
        __asm__ volatile("cli; hlt");
    }
}

/* Resets the processor by faulting with no interrupt table. */
static inline __attribute__((noreturn)) void cpu_triple_fault(void)
{
    static const struct __attribute__((packed))
    {
        uint16_t limit;
        uint64_t base;
    } empty_idt = {0, 0};

    __asm__ volatile("lidt %0; int3" : : "m"(empty_idt));
    cpu_stop();
}

static inline int cpu_paging_on(void)
{
    uint64_t cr0;

    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));

    return (cr0 & 0x80000000u) != 0;
}

static inline uintptr_t cpu_stack_pointer(void)
{
    uintptr_t value;

    __asm__ volatile("mov %%rsp, %0" : "=r"(value));

    return value;
}

/* The physical address of the loaded page tables. */
static inline uintptr_t cpu_address_space(void)
{
    uintptr_t value;

    __asm__ volatile("mov %%cr3, %0" : "=r"(value));

    return value;
}

#endif
