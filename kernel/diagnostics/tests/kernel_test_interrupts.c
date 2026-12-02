#include "kernel_test_interrupts.h"
#include "../../interrupts/irq.h"

int kernel_test_timer_irq(void)
{
    return irq_get_count(0) > 0;
}
