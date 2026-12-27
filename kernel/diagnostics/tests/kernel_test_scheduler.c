#include "kernel_test_scheduler.h"

#include <stdint.h>

#include "cpu/cpu.h"
#include "heap.h"
#include "sched/thread.h"
#include "time/timer.h"

int test_timer_uptime(void)
{
    uint64_t start = timer_ticks();

    /* hlt wakes on every interrupt; a few ticks must pass. */
    for (int i = 0; i < 100 && timer_ticks() < start + 3; ++i)
    {
        cpu_halt();
    }

    return timer_ticks() >= start + 3 &&
           timer_uptime_ms() == timer_ticks() * TIMER_MS_PER_TICK;
}

int test_timer_sleep(void)
{
    uint64_t start = timer_ticks();

    timer_sleep_ms(100);

    uint64_t elapsed = timer_ticks() - start;

    /* 100 ms = 10 ticks; allow one tick of rounding either way. */
    return elapsed >= 10 && elapsed <= 12;
}

/* ---------------------------------------------------------------- */

static void test_thread_set_flag(void* argument)
{
    *(volatile int*)argument = 42;
}

int test_thread_create_join(void)
{
    volatile int flag = 0;
    uint32_t threads_before = scheduler_thread_count();

    thread_t* thread = thread_create("flag", test_thread_set_flag, (void*)&flag);

    if (thread == 0)
    {
        return 0;
    }

    thread_join(thread);

    return flag == 42 && scheduler_thread_count() == threads_before;
}

/* ---------------------------------------------------------------- */

typedef struct
{
    volatile uint32_t counter;
    uint64_t until_tick;
} test_spinner_t;

/* Never yields or sleeps: only the timer can take the CPU away. */
static void test_thread_spin(void* argument)
{
    test_spinner_t* spinner = (test_spinner_t*)argument;

    while (timer_ticks() < spinner->until_tick)
    {
        ++spinner->counter;
    }
}

int test_thread_preemption(void)
{
    uint64_t until = timer_ticks() + 20;     /* 200 ms */

    test_spinner_t a = { 0, until };
    test_spinner_t b = { 0, until };

    thread_t* first = thread_create("spin-a", test_thread_spin, &a);
    thread_t* second = thread_create("spin-b", test_thread_spin, &b);

    if (first == 0 || second == 0)
    {
        thread_join(first);
        thread_join(second);
        return 0;
    }


    thread_join(first);
    thread_join(second);

    /*
     * Both busy loops made progress in the same 200 ms window, so the
     * scheduler must have switched between them on timer ticks.
     */
    return a.counter > 0 && b.counter > 0;
}

/* ---------------------------------------------------------------- */

typedef struct
{
    uint32_t delay_ms;
    uint32_t id;
} test_sleeper_t;

static volatile uint32_t test_wake_order[3];
static volatile uint32_t test_wake_count;

static void test_thread_sleeper(void* argument)
{
    test_sleeper_t* sleeper = (test_sleeper_t*)argument;

    timer_sleep_ms(sleeper->delay_ms);

    uint32_t flags = cpu_irq_save();
    test_wake_order[test_wake_count++] = sleeper->id;
    cpu_irq_restore(flags);
}

int test_thread_sleep_order(void)
{
    test_sleeper_t sleepers[3] =
    {
        { 90, 1 },
        { 30, 2 },
        { 60, 3 }
    };

    thread_t* threads[3];

    test_wake_count = 0;

    for (int i = 0; i < 3; ++i)
    {
        threads[i] = thread_create("sleeper", test_thread_sleeper, &sleepers[i]);
    }

    for (int i = 0; i < 3; ++i)
    {
        if (threads[i] == 0)
        {
            for (int j = 0; j < 3; ++j)
            {
                thread_join(threads[j]);
            }
            return 0;
        }
    }

    for (int i = 0; i < 3; ++i)
    {
        thread_join(threads[i]);
    }

    return test_wake_count == 3 &&
           test_wake_order[0] == 2 &&
           test_wake_order[1] == 3 &&
           test_wake_order[2] == 1;
}

/* ---------------------------------------------------------------- */

static volatile uint32_t test_shared_counter;

static void test_thread_increment(void* argument)
{
    (void)argument;

    for (int i = 0; i < 1000; ++i)
    {
        uint32_t flags = cpu_irq_save();
        ++test_shared_counter;
        cpu_irq_restore(flags);

        if ((i % 100) == 0)
        {
            thread_yield();
        }
    }
}

int test_thread_many(void)
{
    enum { COUNT = 32 };

    thread_t* threads[COUNT];
    heap_stats_t before;
    heap_stats_t after;

    heap_get_stats(&before);
    test_shared_counter = 0;

    int created = 0;

    for (int i = 0; i < COUNT; ++i)
    {
        threads[i] = thread_create("worker", test_thread_increment, 0);

        if (threads[i] != 0)
        {
            ++created;
        }
    }

    for (int i = 0; i < COUNT; ++i)
    {
        thread_join(threads[i]);
    }

    heap_get_stats(&after);

    /* Every stack and thread record was freed again. */
    return created == COUNT &&
           test_shared_counter == COUNT * 1000 &&
           after.used_bytes == before.used_bytes &&
           heap_check();
}
