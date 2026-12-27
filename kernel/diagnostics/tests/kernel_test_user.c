#include "kernel_test_user.h"

#include <stdint.h>

#include "cpu/gdt.h"
#include "heap.h"
#include "interrupts/exception_vectors.h"
#include "memory.h"
#include "paging.h"
#include "process/process.h"
#include "sched/thread.h"
#include "time/timer.h"
#include "vm_layout.h"

/* Keep USER_DATA in sync with user_programs.asm. */
#define USER_CODE  0x00400000u
#define USER_DATA  0x00500000u
#define USER_STACK 0x00600000u
#define STACK_SIZE (2 * MEMORY_PAGE_SIZE)

typedef struct
{
    uint32_t cs_seen;
    uint32_t ss_seen;
    uint32_t stack_ok;
    uint32_t after;
    uint32_t stop;
    uint32_t count[2];
} user_data_t;

#define USER_PROGRAM(name) \
    extern const uint8_t user_program_##name[], user_program_##name##_end[]

USER_PROGRAM(report);
USER_PROGRAM(privileged);
USER_PROGRAM(port_io);
USER_PROGRAM(read_kernel);
USER_PROGRAM(write_code);
USER_PROGRAM(spin);

#define LOAD(name) \
    user_load(user_program_##name, \
        (uint32_t)(user_program_##name##_end - user_program_##name))

/* A process with the program, a zeroed data page and a stack. */
static process_t* user_load(const uint8_t* code, uint32_t size)
{
    process_t* process = process_create("user");

    if (process == 0)
    {
        return 0;
    }

    if (!process_map_memory(process, USER_CODE, size, 0) ||
        !process_write_memory(process, USER_CODE, code, size) ||
        !process_map_memory(process, USER_DATA, MEMORY_PAGE_SIZE,
                            PAGE_WRITABLE) ||
        !process_map_memory(process, USER_STACK, STACK_SIZE, PAGE_WRITABLE))
    {
        process_wait(process, 0);
        return 0;
    }

    return process;
}

static const volatile user_data_t* user_data(const process_t* process)
{
    uint32_t physical = 0;

    paging_translate_user(process->page_directory, USER_DATA, &physical);

    return (const volatile user_data_t*)PHYS_TO_VIRT(physical);
}

/*
 * Runs a loaded program to its end. Copies out its data page first,
 * since process_wait frees it. Returns the exit code, or 0 on failure.
 */
static int user_run(process_t* process, user_data_t* result)
{
    if (process == 0)
    {
        return 0;
    }

    int started = process_start_user_thread(
        process, "user", USER_CODE, USER_STACK + STACK_SIZE) != 0;

    while (process->live_threads != 0)
    {
        timer_sleep_ms(10);
    }

    if (result != 0)
    {
        *result = *(const user_data_t*)user_data(process);
    }

    int code = 0;

    return process_wait(process, &code) && started ? code : 0;
}

int test_user_mode_entry(void)
{
    user_data_t result = { 0 };

    int code = user_run(LOAD(report), &result);

    return code == PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE) &&
           result.cs_seen == GDT_USER_CODE_SELECTOR &&
           result.ss_seen == GDT_USER_DATA_SELECTOR &&
           result.stack_ok == 0x12345678;
}

static int user_expect_fault(process_t* process, int vector)
{
    user_data_t result = { 0 };

    return user_run(process, &result) == PROCESS_EXIT_FAULT(vector) &&
           result.after == 0;
}

int test_user_mode_faults(void)
{
    uint32_t processes_before = process_count();

    return user_expect_fault(LOAD(privileged),
                             EXCEPTION_GENERAL_PROTECTION) &&
           user_expect_fault(LOAD(port_io), EXCEPTION_GENERAL_PROTECTION) &&
           user_expect_fault(LOAD(read_kernel), EXCEPTION_PAGE_FAULT) &&
           user_expect_fault(LOAD(write_code), EXCEPTION_PAGE_FAULT) &&
           process_count() == processes_before;
}

/* Two programs, one of them with two threads, all spinning in ring 3. */
int test_user_mode_preemption(void)
{
    process_t* first = LOAD(spin);
    process_t* second = LOAD(spin);

    /* The two threads of `first` use different pages of its stack. */
    int started =
        first != 0 && second != 0 &&
        process_start_user_thread(first, "a", USER_CODE,
                                  USER_STACK + STACK_SIZE) != 0 &&
        process_start_user_thread(first, "b", USER_CODE,
                                  USER_STACK + MEMORY_PAGE_SIZE) != 0 &&
        process_start_user_thread(second, "c", USER_CODE,
                                  USER_STACK + STACK_SIZE) != 0;

    int passed = 0;

    if (started)
    {
        timer_sleep_ms(100);

        const volatile user_data_t* one = user_data(first);
        const volatile user_data_t* two = user_data(second);
        uint32_t seen[3] = { one->count[0], one->count[1], two->count[0] };

        timer_sleep_ms(100);

        /* All three keep running, so each was preempted and resumed. */
        passed = seen[0] != 0 && seen[1] != 0 && seen[2] != 0 &&
                 one->count[0] != seen[0] && one->count[1] != seen[1] &&
                 two->count[0] != seen[2] &&
                 first->live_threads == 2 && second->live_threads == 1;
    }

    uint32_t stop = 1;
    int codes[2] = { 0, 0 };
    process_t* processes[2] = { first, second };

    for (int i = 0; i < 2; ++i)
    {
        process_write_memory(processes[i],
            USER_DATA + __builtin_offsetof(user_data_t, stop),
            &stop, sizeof(stop));
        process_wait(processes[i], &codes[i]);
    }

    return passed &&
           codes[0] == PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE) &&
           codes[1] == PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE);
}

int test_user_mode_memory_freed(void)
{
    heap_stats_t heap_before;
    heap_stats_t heap_after;
    int expected = PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE);

    /* The first round may grow the heap, which never shrinks. */
    if (user_run(LOAD(report), 0) != expected)
    {
        return 0;
    }

    uint32_t pages_before = memory_get_free_pages();
    heap_get_stats(&heap_before);

    for (int i = 0; i < 10; ++i)
    {
        if (user_run(LOAD(report), 0) != expected)
        {
            return 0;
        }
    }

    heap_get_stats(&heap_after);

    return memory_get_free_pages() == pages_before &&
           heap_after.used_bytes == heap_before.used_bytes &&
           heap_check();
}
