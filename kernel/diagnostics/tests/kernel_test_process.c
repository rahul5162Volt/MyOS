#include "kernel_test_process.h"

#include <stdint.h>

#include "heap.h"
#include "memory.h"
#include "paging.h"
#include "process/process.h"
#include "sched/thread.h"
#include "time/timer.h"
#include "vm_layout.h"

/* Where the test processes put their memory. */
#define TEST_ADDRESS 0x00400000u

typedef struct
{
    uint32_t value;
    volatile uint32_t pid_seen;
    volatile int passed;
} test_process_t;

static void test_process_report(void* argument)
{
    test_process_t* test = (test_process_t*)argument;

    test->pid_seen = process_current()->pid;

    process_exit((int)test->value);
}

int test_process_create_exit(void)
{
    uint32_t processes_before = process_count();
    test_process_t a = { 7, 0, 0 };
    test_process_t b = { 9, 0, 0 };

    process_t* first = process_create("first");
    process_t* second = process_create("second");

    if (first == 0 || second == 0)
    {
        process_wait(first, 0);
        process_wait(second, 0);
        return 0;
    }

    uint32_t first_pid = first->pid;
    uint32_t second_pid = second->pid;

    thread_t* one = process_start_thread(first, "a", test_process_report, &a);
    thread_t* two = process_start_thread(second, "b", test_process_report, &b);

    int code_a = -1;
    int code_b = -1;
    int waited = process_wait(first, &code_a) && process_wait(second, &code_b);

    return one != 0 && two != 0 && waited &&
           first_pid != 0 && second_pid > first_pid &&
           a.pid_seen == first_pid && b.pid_seen == second_pid &&
           code_a == 7 && code_b == 9 &&
           process_current() == 0 &&
           process_count() == processes_before;
}

/* ---------------------------------------------------------------- */

/* Writes its own value, lets the other process run, reads it back. */
static void test_process_own_memory(void* argument)
{
    test_process_t* test = (test_process_t*)argument;
    volatile uint32_t* memory = (volatile uint32_t*)(uintptr_t)TEST_ADDRESS;
    int passed = *memory == 0;              /* handed out zeroed */

    *memory = test->value;

    for (int i = 0; i < 5; ++i)
    {
        timer_sleep_ms(10);
        passed = passed && *memory == test->value;
    }

    test->passed = passed;
}

int test_process_address_spaces(void)
{
    test_process_t a = { 0xAAAA0001u, 0, 0 };
    test_process_t b = { 0xBBBB0002u, 0, 0 };

    process_t* first = process_create("first");
    process_t* second = process_create("second");

    int ready =
        first != 0 && second != 0 &&
        process_map_memory(first, TEST_ADDRESS, 4, PAGE_WRITABLE) &&
        process_map_memory(second, TEST_ADDRESS, 4, PAGE_WRITABLE);

    uint32_t page_a = 0;
    uint32_t page_b = 0;
    int separate = 0;

    if (ready)
    {
        separate =
            paging_translate_user(first->page_directory, TEST_ADDRESS, &page_a) &&
            paging_translate_user(second->page_directory, TEST_ADDRESS, &page_b) &&
            page_a != page_b &&
            !paging_translate(TEST_ADDRESS, 0) &&   /* not in the kernel's */
            /* Overlaps, page 0 and kernel addresses are refused. */
            !process_map_memory(first, TEST_ADDRESS, 4, PAGE_WRITABLE) &&
            !process_map_memory(first, 0, 4, PAGE_WRITABLE) &&
            !process_map_memory(first, USER_SPACE_END - MEMORY_PAGE_SIZE,
                                2 * MEMORY_PAGE_SIZE, PAGE_WRITABLE);

        separate = separate &&
            process_start_thread(first, "a", test_process_own_memory, &a) != 0 &&
            process_start_thread(second, "b", test_process_own_memory, &b) != 0;
    }

    process_wait(first, 0);
    process_wait(second, 0);

    return separate && a.passed && b.passed;
}

/* ---------------------------------------------------------------- */

static void test_process_add(void* argument)
{
    (void)argument;

    ++*(volatile uint32_t*)(uintptr_t)TEST_ADDRESS;
}

/* thread_create() inside a process makes another thread of it. */
static void test_process_spawn(void* argument)
{
    test_process_t* test = (test_process_t*)argument;
    volatile uint32_t* memory = (volatile uint32_t*)(uintptr_t)TEST_ADDRESS;

    *memory = 1;

    thread_t* child = thread_create("child", test_process_add, 0);

    if (child == 0)
    {
        return;
    }

    int same = child->process == process_current();

    thread_join(child);

    test->passed = same && *memory == 2;
}

int test_process_threads(void)
{
    test_process_t test = { 0, 0, 0 };
    process_t* process = process_create("threads");

    if (process == 0)
    {
        return 0;
    }

    int started =
        process_map_memory(process, TEST_ADDRESS, 4, PAGE_WRITABLE) &&
        process_start_thread(process, "parent", test_process_spawn, &test) != 0;

    process_wait(process, 0);

    return started && test.passed;
}

/* ---------------------------------------------------------------- */

static void test_process_sleep_forever(void* argument)
{
    (void)argument;

    while (1)
    {
        timer_sleep_ms(10);
    }
}

static void test_process_spin_forever(void* argument)
{
    (void)argument;

    while (1)
    {
    }
}

/* Blocks in thread_join, so killing it must clear the joiner link. */
static void test_process_join_forever(void* argument)
{
    thread_join((thread_t*)argument);
}

static void test_process_quit(void* argument)
{
    (void)argument;

    timer_sleep_ms(50);
    process_exit(3);
}

int test_process_exit_kills_threads(void)
{
    uint32_t threads_before = scheduler_thread_count();
    process_t* process = process_create("quit");

    if (process == 0)
    {
        return 0;
    }

    thread_t* sleeper = process_start_thread(
        process, "sleeper", test_process_sleep_forever, 0);
    thread_t* spinner = process_start_thread(
        process, "spinner", test_process_spin_forever, 0);
    thread_t* joiner = 0;

    if (sleeper != 0)
    {
        joiner = process_start_thread(
            process, "joiner", test_process_join_forever, sleeper);
    }

    /* Without this one the process would never end. */
    if (process_start_thread(process, "quit", test_process_quit, 0) == 0)
    {
        for (thread_t* thread = process->threads; thread != 0;
             thread = thread->process_next)
        {
            thread_kill(thread);
        }

        process_wait(process, 0);
        return 0;
    }

    int code = -1;

    process_wait(process, &code);

    return sleeper != 0 && spinner != 0 && joiner != 0 && code == 3 &&
           scheduler_thread_count() == threads_before;
}

/* ---------------------------------------------------------------- */

static void test_process_touch(void* argument)
{
    (void)argument;

    /* First and last word of both ranges. */
    *(volatile uint32_t*)(uintptr_t)TEST_ADDRESS = 1;
    *(volatile uint32_t*)(uintptr_t)(TEST_ADDRESS + 0x10000 - 4) = 2;
    *(volatile uint32_t*)(uintptr_t)(USER_SPACE_END - 4) = 3;
}

static int test_process_cycle(void)
{
    process_t* process = process_create("memory");

    if (process == 0)
    {
        return 0;
    }

    /* 16 pages low down and 4 at the very top: two page tables. */
    int started =
        process_map_memory(process, TEST_ADDRESS, 0x10000, PAGE_WRITABLE) &&
        process_map_memory(process, USER_SPACE_END - 0x4000, 0x4000,
                           PAGE_WRITABLE) &&
        process_start_thread(process, "touch", test_process_touch, 0) != 0;

    return process_wait(process, 0) && started;
}

int test_process_memory_freed(void)
{
    heap_stats_t heap_before;
    heap_stats_t heap_after;

    /* The first round may grow the heap, which never shrinks. */
    if (!test_process_cycle())
    {
        return 0;
    }

    uint32_t pages_before = memory_get_free_pages();
    heap_get_stats(&heap_before);

    for (int i = 0; i < 50; ++i)
    {
        if (!test_process_cycle())
        {
            return 0;
        }
    }

    heap_get_stats(&heap_after);

    return memory_get_free_pages() == pages_before &&
           heap_after.used_bytes == heap_before.used_bytes &&
           heap_check();
}
