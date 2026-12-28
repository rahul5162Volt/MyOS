#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

/*
 * System clock: the local APIC timer, or the PIT on a PC without one.
 * Either way it arrives as IRQ0.
 *
 * Ticks count from boot. At TIMER_HZ = 100 one tick is 10 ms, which is
 * also the scheduler's time slice.
 */

#define TIMER_HZ          100
#define TIMER_MS_PER_TICK (1000 / TIMER_HZ)

/* Starts the ticks. Call after irq_initialize(), with interrupts off. */
void timer_initialize(void);

int timer_uses_apic(void);

/* Called from the IRQ0 handler. */
void timer_irq_handler(void);

uint64_t timer_ticks(void);
uint64_t timer_uptime_ms(void);

/*
 * Waits at least `milliseconds`. Inside a thread it blocks and lets
 * other threads run; before the scheduler starts it halts the CPU
 * between ticks.
 */
void timer_sleep_ms(uint32_t milliseconds);

/*
 * Time limits for polled hardware. Ticks stand still while interrupts
 * are off, as in a system call, so these count processor cycles.
 */

/* Measures the cycle counter against the ticks. Call once, with interrupts on. */
void timer_calibrate(void);

/* The cycle count `milliseconds` from now, for timer_expired(). */
uint64_t timer_deadline(uint32_t milliseconds);

int timer_expired(uint64_t deadline);

#endif
