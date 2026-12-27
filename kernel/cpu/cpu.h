#ifndef CPU_H
#define CPU_H

#include <stdint.h>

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
    uint32_t flags;

    __asm__ volatile("pushf\n\t"
                     "pop %0\n\t"
                     "cli"
                     : "=r"(flags)
                     :
                     : "memory");

    return flags;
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
    uint32_t flags;

    __asm__ volatile("pushf\n\tpop %0" : "=r"(flags));

    return (flags & 0x200) != 0;
}

static inline void cpu_halt(void)
{
    __asm__ volatile("hlt");
}

#endif
