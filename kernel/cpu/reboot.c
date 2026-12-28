#include "reboot.h"

#include <stdint.h>

#include "io.h"
#include "kprintf.h"

void cpu_reboot(void)
{
    static const struct __attribute__((packed))
    {
        uint16_t limit;
        uint32_t base;
    } empty_idt = {0, 0};

    kprintf("Restarting\n");
    __asm__ volatile("cli");

    /* Ask the keyboard controller to pulse the CPU reset line. */
    for (uint32_t i = 0; i < 100000 && (inb(0x64) & 0x02); ++i)
    {
    }

    outb(0x64, 0xFE);

    for (volatile uint32_t i = 0; i < 1000000; ++i)
    {
    }

    /* No reset: a fault with no IDT resets the CPU. */
    __asm__ volatile("lidt %0; int3" : : "m"(empty_idt));

    for (;;)
    {
        __asm__ volatile("hlt");
    }
}
