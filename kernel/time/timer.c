#include "timer.h"

#include "cpu/cpu.h"
#include "interrupts/apic.h"
#include "interrupts/irq.h"
#include "interrupts/pit.h"
#include "kprintf.h"
#include "sched/thread.h"

static volatile uint64_t timer_tick_count;
static int timer_apic;

#define TIMER_CALIBRATION_TICKS 5

/* Until measured: a very fast processor, so that no limit ends early. */
static uint32_t timer_cycles_per_ms = 5000000;

void timer_initialize(void)
{
    timer_tick_count = 0;

    if (irq_uses_apic() && apic_timer_start(TIMER_HZ, IRQ_FIRST_VECTOR))
    {
        timer_apic = 1;
        kprintf("Timer: local APIC\n");
        return;
    }

    pit_initialize(TIMER_HZ);
    irq_enable(0);
    kprintf("Timer: PIT\n");
}

int timer_uses_apic(void)
{
    return timer_apic;
}

void timer_irq_handler(void)
{
    ++timer_tick_count;

    /* May switch to another thread; returns when this one runs again. */
    scheduler_tick();
}

uint64_t timer_ticks(void)
{
    /*
     * Lock-free read: the 64-bit counter is two 32-bit halves, so re-read
     * the high half until it is stable. No cli/sti here, so a busy loop
     * that polls the clock never holds interrupts off.
     */
    const volatile uint32_t* halves = (const volatile uint32_t*)&timer_tick_count;
    uint32_t high;
    uint32_t low;

    do
    {
        high = halves[1];
        low = halves[0];
    } while (high != halves[1]);

    return ((uint64_t)high << 32) | low;
}

uint64_t timer_uptime_ms(void)
{
    return timer_ticks() * TIMER_MS_PER_TICK;
}

void timer_sleep_ms(uint32_t milliseconds)
{
    uint64_t ticks = ((uint64_t)milliseconds + TIMER_MS_PER_TICK - 1) / TIMER_MS_PER_TICK;

    if (ticks == 0)
    {
        ticks = 1;
    }

    uint64_t wake_tick = timer_ticks() + ticks;

    if (scheduler_is_running())
    {
        thread_sleep_until(wake_tick);
        return;
    }

    while (timer_ticks() < wake_tick)
    {
        cpu_halt();
    }
}

void timer_calibrate(void)
{
    uint64_t tick = timer_ticks();

    /* Start on the edge of a tick. */
    while (timer_ticks() == tick)
    {
    }

    uint64_t start = cpu_cycles();

    tick = timer_ticks() + TIMER_CALIBRATION_TICKS;

    while (timer_ticks() < tick)
    {
    }

    /* The difference fits 32 bits, so no 64-bit division is needed. */
    uint32_t cycles = (uint32_t)(cpu_cycles() - start);
    uint32_t per_ms = cycles / (TIMER_CALIBRATION_TICKS * TIMER_MS_PER_TICK);

    if (per_ms != 0)
    {
        timer_cycles_per_ms = per_ms;
    }
}

uint64_t timer_deadline(uint32_t milliseconds)
{
    return cpu_cycles() + (uint64_t)milliseconds * timer_cycles_per_ms;
}

int timer_expired(uint64_t deadline)
{
    return cpu_cycles() >= deadline;
}
