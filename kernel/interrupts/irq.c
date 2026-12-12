#include "irq.h"

#include "../../drivers/keyboard/keyboard.h"
#include "pic.h"
#include "time/timer.h"

static volatile uint32_t irq_counts[16];

void irq_initialize(void)
{
    for (int i = 0; i < 16; ++i)
    {
        irq_counts[i] = 0;
    }
}

void irq_dispatch(uint32_t vector)
{
    if (vector < 32 || vector > 47)
    {
        return;
    }

    uint8_t irq =
        (uint8_t)(vector - 32);

    irq_counts[irq]++;

    /*
     * Acknowledge first: the timer handler may switch to another
     * thread and not come back here for a while, and the PIC must not
     * be left waiting for an EOI in the meantime.
     */
    pic_send_eoi(irq);

    if (irq == 0)
    {
        timer_irq_handler();
    }
    else if (irq == 1)
    {
        keyboard_irq_handler();
    }
}

uint32_t irq_get_count(uint8_t irq)
{
    if (irq >= 16)
    {
        return 0;
    }

    return irq_counts[irq];
}
