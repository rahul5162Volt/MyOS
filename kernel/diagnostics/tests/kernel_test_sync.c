#include "kernel_test_sync.h"

#include <stdint.h>

#include "cpu/cpu.h"
#include "sched/thread.h"
#include "sync/sync.h"
#include "time/timer.h"

#define TEST_WAITERS 3

static wait_queue_t test_queue;
static mutex_t test_mutex;
static semaphore_t test_items;
static semaphore_t test_space;

/* Order in which the waiters got through. */
static volatile uint32_t test_order[TEST_WAITERS];
static volatile uint32_t test_passed;

static void test_record(void* argument)
{
    uint32_t flags = cpu_irq_save();
    test_order[test_passed++] = (uint32_t)(uintptr_t)argument;
    cpu_irq_restore(flags);
}

static void test_queue_waiter(void* argument)
{
    uint32_t flags = cpu_irq_save();
    wait_queue_sleep(&test_queue);
    cpu_irq_restore(flags);

    test_record(argument);
}

static void test_mutex_waiter(void* argument)
{
    mutex_lock(&test_mutex);
    test_record(argument);
    mutex_unlock(&test_mutex);
}

static void test_semaphore_waiter(void* argument)
{
    semaphore_wait(&test_items);
    test_record(argument);
}

/* Starts waiter `number` and gives it time to block. */
static thread_t* test_start(thread_entry_t entry, uint32_t number)
{
    thread_t* thread =
        thread_create("waiter", entry, (void*)(uintptr_t)number);

    timer_sleep_ms(20);

    return thread;
}

static int test_blocked(const thread_t* thread)
{
    return thread != 0 && thread->state == THREAD_BLOCKED;
}

static int test_in_order(void)
{
    return test_passed == 3 && test_order[0] == 1 &&
           test_order[1] == 2 && test_order[2] == 3;
}

int test_sync_wait_queue(void)
{
    thread_t* threads[TEST_WAITERS];
    int ok = 1;

    test_passed = 0;

    for (uint32_t i = 0; i < TEST_WAITERS; ++i)
    {
        threads[i] = test_start(test_queue_waiter, i + 1);
        ok = ok && test_blocked(threads[i]);
    }

    if (ok)
    {
        wait_queue_wake_one(&test_queue);
        timer_sleep_ms(20);
        ok = test_passed == 1 && test_order[0] == 1;
    }

    wait_queue_wake_all(&test_queue);

    for (uint32_t i = 0; i < TEST_WAITERS; ++i)
    {
        thread_join(threads[i]);
    }

    return ok && test_passed == 3;
}

/* ---------------------------------------------------------------- */

static volatile uint32_t test_counter;

/* Loses updates unless the mutex really keeps the others out. */
static void test_mutex_increment(void* argument)
{
    (void)argument;

    for (int i = 0; i < 200; ++i)
    {
        mutex_lock(&test_mutex);
        uint32_t value = test_counter;
        thread_yield();
        test_counter = value + 1;
        mutex_unlock(&test_mutex);
    }
}

int test_sync_mutex_exclusion(void)
{
    thread_t* threads[4];
    int created = 0;

    test_counter = 0;

    for (int i = 0; i < 4; ++i)
    {
        threads[i] = thread_create("adder", test_mutex_increment, 0);
        created += threads[i] != 0;
    }

    for (int i = 0; i < 4; ++i)
    {
        thread_join(threads[i]);
    }

    return created == 4 && test_counter == 800 && test_mutex.owner == 0;
}

int test_sync_mutex_blocking(void)
{
    thread_t* threads[TEST_WAITERS];
    uint64_t ticks[TEST_WAITERS];

    test_passed = 0;

    int ok = mutex_try_lock(&test_mutex) && !mutex_try_lock(&test_mutex);

    for (uint32_t i = 0; i < TEST_WAITERS; ++i)
    {
        threads[i] = test_start(test_mutex_waiter, i + 1);
        ok = ok && test_blocked(threads[i]);
        ticks[i] = threads[i] != 0 ? threads[i]->ticks_run : 0;
    }

    timer_sleep_ms(50);

    /* Blocked, not spinning: none of them got any CPU time meanwhile. */
    for (uint32_t i = 0; i < TEST_WAITERS; ++i)
    {
        ok = ok && threads[i]->ticks_run == ticks[i];
    }

    ok = mutex_unlock(&test_mutex) && ok;

    /* It now belongs to the first waiter, so we can't unlock it again. */
    ok = !mutex_unlock(&test_mutex) && ok;

    for (uint32_t i = 0; i < TEST_WAITERS; ++i)
    {
        thread_join(threads[i]);
    }

    return ok && test_in_order() && test_mutex.owner == 0;
}

/* ---------------------------------------------------------------- */

#define TEST_BUFFER_SIZE 4
#define TEST_ITEMS       100

static volatile uint32_t test_buffer[TEST_BUFFER_SIZE];
static volatile uint32_t test_sum;

static void test_consumer(void* argument)
{
    (void)argument;

    for (uint32_t i = 0; i < TEST_ITEMS; ++i)
    {
        semaphore_wait(&test_items);
        test_sum += test_buffer[i % TEST_BUFFER_SIZE];
        semaphore_post(&test_space);
    }
}

int test_sync_semaphore(void)
{
    semaphore_initialize(&test_items, 0);
    semaphore_initialize(&test_space, TEST_BUFFER_SIZE);
    test_sum = 0;

    thread_t* consumer = thread_create("consumer", test_consumer, 0);

    if (consumer == 0)
    {
        return 0;
    }

    for (uint32_t i = 0; i < TEST_ITEMS; ++i)
    {
        semaphore_wait(&test_space);
        test_buffer[i % TEST_BUFFER_SIZE] = i + 1;
        semaphore_post(&test_items);
    }

    thread_join(consumer);

    return test_sum == TEST_ITEMS * (TEST_ITEMS + 1) / 2 &&
           test_items.count == 0 &&
           test_space.count == TEST_BUFFER_SIZE &&
           !semaphore_try_wait(&test_items);
}

/* ---------------------------------------------------------------- */

static void test_mutex_holder(void* argument)
{
    (void)argument;

    mutex_lock(&test_mutex);
    timer_sleep_ms(10000);
}

int test_sync_killed(void)
{
    test_passed = 0;
    semaphore_initialize(&test_items, 0);

    /* The holder of a mutex, and a thread queued for it before another. */
    thread_t* holder = test_start(test_mutex_holder, 0);
    thread_t* queued = test_start(test_mutex_waiter, 1);
    thread_t* next = test_start(test_mutex_waiter, 2);

    int ok = holder != 0 && test_blocked(queued) && test_blocked(next);

    thread_kill(queued);
    thread_kill(holder);

    thread_join(holder);
    thread_join(queued);
    thread_join(next);

    ok = ok && test_passed == 1 && test_order[0] == 2 &&
         test_mutex.owner == 0;

    /* Killed after a post woke it, before it ran: the unit survives. */
    test_passed = 0;
    thread_t* doomed = test_start(test_semaphore_waiter, 1);
    ok = ok && test_blocked(doomed);

    uint32_t flags = cpu_irq_save();
    semaphore_post(&test_items);
    thread_kill(doomed);
    cpu_irq_restore(flags);

    thread_join(doomed);

    return ok && test_passed == 0 && semaphore_try_wait(&test_items);
}
