#include "kernel_test_interrupts.h"
#include "../../interrupts/apic.h"
#include "../../interrupts/irq.h"
#include "../../interrupts/pic.h"
#include "../../interrupts/pit.h"

#include "acpi.h"
#include "string.h"
#include "time/timer.h"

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

        __asm__ volatile("hlt");
    }

    return 0;
}

#define TEST_MADT_LENGTH 82

static void test_madt_seal(uint8_t* table)
{
    uint8_t sum = 0;

    table[9] = 0;

    for (int i = 0; i < TEST_MADT_LENGTH; ++i)
    {
        sum = (uint8_t)(sum + table[i]);
    }

    table[9] = (uint8_t)-sum;
}

int test_acpi_madt(void)
{
    /* Header, local APIC address 0xFEE00000, then four entries. */
    static const uint8_t entries[] = {
        0, 8,  0, 0, 1, 0, 0,    0,                /* processor, enabled */
        0, 8,  1, 1, 0, 0, 0,    0,                /* processor, disabled */
        1, 12, 2, 0, 0, 0, 0xC0, 0xFE, 0, 0, 0, 0, /* IO-APIC at 0xFEC00000 */
        2, 10, 0, 0, 2, 0, 0,    0,    0, 0,       /* IRQ0 is interrupt 2 */
    };
    uint8_t table[TEST_MADT_LENGTH] = {'A', 'P', 'I', 'C', TEST_MADT_LENGTH};
    acpi_madt_t madt;

    table[38] = 0xE0;
    table[39] = 0xFE;
    memcpy(table + 44, entries, sizeof(entries));
    test_madt_seal(table);

    if (!acpi_parse_madt(table, sizeof(table), &madt))
    {
        return 0;
    }

    int read = madt.local_apic_address == 0xFEE00000u && madt.cpu_count == 1 &&
               madt.io_apic_count == 1 && madt.io_apics[0].address == 0xFEC00000u &&
               madt.isa_gsi[0] == 2 && madt.isa_gsi[1] == 1;

    int truncated = !acpi_parse_madt(table, sizeof(table) - 1, &madt);

    table[45] = 0; /* an entry of no length would never end */
    test_madt_seal(table);

    int endless = !acpi_parse_madt(table, sizeof(table), &madt);

    table[9]++;

    return read && truncated && endless && !acpi_parse_madt(table, sizeof(table), &madt);
}

int test_interrupt_routing(void)
{
    if (!irq_uses_apic())
    {
        return !pic_is_disabled();
    }

    return pic_is_disabled() && apic_isa_vector(1) == IRQ_FIRST_VECTOR + 1 &&
           apic_isa_vector(12) == IRQ_FIRST_VECTOR + 12 && timer_uses_apic();
}

int test_timer_rate(void)
{
    const uint32_t wait_ms = 50;
    const uint64_t expected = wait_ms / TIMER_MS_PER_TICK;

    /* Another thread or a busy host can stretch one measurement. */
    for (int attempt = 0; attempt < 5; ++attempt)
    {
        uint64_t start = timer_ticks();

        if (!pit_wait_ms(wait_ms))
        {
            return 1; /* no channel 2 to measure with */
        }

        uint64_t ticks = timer_ticks() - start;

        if (ticks + 1 >= expected && ticks <= expected + 1)
        {
            return 1;
        }
    }

    return 0;
}
