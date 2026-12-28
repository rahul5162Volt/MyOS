#ifndef KERNEL_TEST_INTERRUPTS_H
#define KERNEL_TEST_INTERRUPTS_H

int kernel_test_timer_irq(void);

/* A made-up MADT is read right, and damaged ones are refused. */
int test_acpi_madt(void);

/* With the APIC, device IRQs go through the IO-APIC and the PIC is silent. */
int test_interrupt_routing(void);

/* The clock runs at TIMER_HZ, as measured by the PIT. */
int test_timer_rate(void);

#endif
