#include "pit.h"

#include "io.h"

#define PIT_COMMAND 0x43
#define PIT_CHANNEL0 0x40

#define PIT_BASE_FREQUENCY 1193182

void pit_initialize(uint32_t frequency)
{
    if (frequency == 0)
    {
        return;
    }

    if (frequency > PIT_BASE_FREQUENCY)
    {
        return;
    }

    uint32_t divisor =
        PIT_BASE_FREQUENCY / frequency;

    if (divisor == 0)
    {
        divisor = 1;
    }

    if (divisor > 0xFFFF)
    {
        divisor = 0xFFFF;
    }

    outb(PIT_COMMAND, 0x36);

    outb(
        PIT_CHANNEL0,
        (unsigned char)(divisor & 0xFF)
    );

    outb(
        PIT_CHANNEL0,
        (unsigned char)((divisor >> 8) & 0xFF)
    );
}
