#include "irq.h"

#include "apic.h"
#include "kprintf.h"
#include "pic.h"
#include "ps2.h"
#include "time/timer.h"

static volatile uint32_t irq_counts[16];

static int irq_apic;

void irq_initialize(void)
{
    for (int i = 0; i < 16; ++i)
    {
        irq_counts[i] = 0;
    }

    /* The PIC is set up either way: moved off the exception vectors. */
    pic_initialize();

    irq_apic = apic_initialize();

    if (irq_apic)
    {
        pic_disable();
        kprintf("Interrupts: APIC, %u processor(s)\n", (unsigned)apic_cpu_count());
    }
    else
    {
        kprintf("Interrupts: PIC (no usable APIC)\n");
    }
}

void irq_enable(uint8_t irq)
{
    if (!irq_apic)
    {
        pic_unmask_irq(irq);
    }
    else if (!apic_route_isa_irq(irq, (uint8_t)(IRQ_FIRST_VECTOR + irq)))
    {
        kprintf("No IO-APIC input for IRQ%u\n", (unsigned)irq);
    }
}

int irq_uses_apic(void)
{
    return irq_apic;
}

void irq_dispatch(uint32_t vector)
{
    if (vector < IRQ_FIRST_VECTOR || vector >= IRQ_FIRST_VECTOR + 16)
    {
        return;
    }

    uint8_t irq = (uint8_t)(vector - IRQ_FIRST_VECTOR);

    irq_counts[irq]++;

    /*
     * Acknowledge first: the timer handler may switch to another
     * thread and not come back here for a while, and the controller must
     * not be left waiting for an EOI in the meantime.
     */
    if (irq_apic)
    {
        apic_send_eoi();
    }
    else
    {
        pic_send_eoi(irq);
    }

    if (irq == 0)
    {
        timer_irq_handler();
    }
    else if (irq == 1 || irq == 12)
    {
        ps2_irq_handler();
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
