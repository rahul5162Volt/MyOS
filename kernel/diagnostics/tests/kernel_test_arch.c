#include "kernel_test_arch.h"

#include <stdint.h>

#include "arch.h"
#include "heap.h"
#include "string.h"
#include "time/timer.h"
#include "sched/thread.h"

/* A new context must lie at the top of the stack it was given, and nowhere else. */
int test_arch_context(void)
{
    uint8_t* stack = kmalloc(THREAD_STACK_SIZE);

    if (stack == 0)
    {
        return 0;
    }

    memset(stack, 0xA5, THREAD_STACK_SIZE);

    uintptr_t top = (uintptr_t)stack + THREAD_STACK_SIZE;
    uintptr_t pointer = arch_context_create(stack, THREAD_STACK_SIZE);
    int inside = pointer > (uintptr_t)stack && pointer < top && pointer % sizeof(uintptr_t) == 0;

    int untouched = 1;

    for (uint32_t i = 0; inside && i < pointer - (uintptr_t)stack; ++i)
    {
        untouched = untouched && stack[i] == 0xA5;
    }

    kfree(stack);

    return inside && untouched;
}

#define FLOAT_ROUNDS 20

static volatile int float_wrong;

/*
 * Keeps a value on the x87 stack while other threads run. The kernel
 * itself never touches these registers, so only a switch could lose it.
 */
static void float_keeper(void* argument)
{
    uint64_t value = *(const uint64_t*)argument;
    uint64_t back = 0;

    __asm__ volatile("fildll %0" : : "m"(value));

    for (uint32_t i = 0; i < FLOAT_ROUNDS; ++i)
    {
        thread_yield();
    }

    timer_sleep_ms(20);

    __asm__ volatile("fistpll %0" : "=m"(back));

    if (back != value)
    {
        float_wrong = 1;
    }
}

/* Each thread has floating-point registers of its own. */
int test_thread_float_state(void)
{
    static const uint64_t values[] = {1234567, 7654321};

    float_wrong = 0;

    thread_t* first = thread_create("float1", float_keeper, (void*)&values[0]);
    thread_t* second = thread_create("float2", float_keeper, (void*)&values[1]);

    thread_join(first);
    thread_join(second);

    return first != 0 && second != 0 && !float_wrong;
}
