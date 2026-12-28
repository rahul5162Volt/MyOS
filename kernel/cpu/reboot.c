#include "reboot.h"

#include <stdint.h>

#include "cpu.h"
#include "io.h"
#include "kprintf.h"

void cpu_reboot(void)
{
    kprintf("Restarting\n");
    cpu_interrupts_disable();

    /* Ask the keyboard controller to pulse the CPU reset line. */
    for (uint32_t i = 0; i < 100000 && (inb(0x64) & 0x02); ++i)
    {
    }

    outb(0x64, 0xFE);

    for (volatile uint32_t i = 0; i < 1000000; ++i)
    {
    }

    /* No reset: make the processor reset itself. */
    cpu_triple_fault();
}
