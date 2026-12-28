#include "pit.h"

#include "io.h"

#define PIT_COMMAND  0x43
#define PIT_CHANNEL0 0x40

#define PIT_BASE_FREQUENCY 1193182

/* Channel 2 drives the speaker; this port gates it and shows its output. */
#define PIT_CHANNEL2     0x42
#define PIT_GATE_PORT    0x61
#define PIT_GATE_ENABLE  0x01
#define PIT_GATE_SPEAKER 0x02
#define PIT_GATE_OUTPUT  0x20

/* Port reads before giving up: each takes about a microsecond. */
#define PIT_WAIT_TIMEOUT 1000000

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

    uint32_t divisor = PIT_BASE_FREQUENCY / frequency;

    if (divisor == 0)
    {
        divisor = 1;
    }

    if (divisor > 0xFFFF)
    {
        divisor = 0xFFFF;
    }

    outb(PIT_COMMAND, 0x36);

    outb(PIT_CHANNEL0, (unsigned char)(divisor & 0xFF));

    outb(PIT_CHANNEL0, (unsigned char)((divisor >> 8) & 0xFF));
}

int pit_wait_ms(uint32_t milliseconds)
{
    uint32_t count = PIT_BASE_FREQUENCY / 1000 * milliseconds;

    if (count == 0 || count > 0xFFFF)
    {
        return 0;
    }

    unsigned char gate = inb(PIT_GATE_PORT);

    outb(PIT_GATE_PORT, (unsigned char)((gate & ~PIT_GATE_SPEAKER) | PIT_GATE_ENABLE));

    /* Channel 2, both bytes, mode 0: the output rises when the count ends. */
    outb(PIT_COMMAND, 0xB0);
    outb(PIT_CHANNEL2, (unsigned char)(count & 0xFF));
    outb(PIT_CHANNEL2, (unsigned char)((count >> 8) & 0xFF));

    int ended = 0;

    for (uint32_t i = 0; i < PIT_WAIT_TIMEOUT && !ended; ++i)
    {
        ended = (inb(PIT_GATE_PORT) & PIT_GATE_OUTPUT) != 0;
    }

    outb(PIT_GATE_PORT, gate);

    return ended;
}
