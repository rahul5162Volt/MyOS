#include "kernel_test_interrupts.h"
#include "../../interrupts/irq.h"

/*
 * Waits for the first timer tick instead of assuming one has already
 * happened. hlt sleeps until the next interrupt; at 100 Hz, 50 wakeups
 * is far more than enough.
 */
int kernel_test_timer_irq(void)
{
    for (int attempt = 0; attempt < 50; ++attempt)
    {
        if (irq_get_count(0) > 0)
        {
            return 1;
        }

        __asm__ volatile ("hlt");
    }

    return 0;
}
