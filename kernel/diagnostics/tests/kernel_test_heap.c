#include "kernel_test_heap.h"

#include <stdint.h>

#include "heap.h"

/*
 * Every test leaves the heap as it found it (all its blocks freed) and
 * ends with heap_check(), so a bug in one shows up as a failure there
 * rather than as a mysterious crash later.
 */

static int test_heap_aligned(void* pointer)
{
    return pointer != 0 && ((uintptr_t)pointer % HEAP_ALIGNMENT) == 0;
}

static void test_heap_fill(void* pointer, uint32_t size, uint8_t seed)
{
    uint8_t* bytes = (uint8_t*)pointer;

    for (uint32_t i = 0; i < size; ++i)
    {
        bytes[i] = (uint8_t)(seed + i * 7);
    }
}

static int test_heap_verify(const void* pointer, uint32_t size, uint8_t seed)
{
    const uint8_t* bytes = (const uint8_t*)pointer;

    for (uint32_t i = 0; i < size; ++i)
    {
        if (bytes[i] != (uint8_t)(seed + i * 7))
        {
            return 0;
        }
    }

    return 1;
}

int test_heap_allocation(void)
{
    void* pointer = kmalloc(100);

    if (!test_heap_aligned(pointer))
    {
        return 0;
    }

    test_heap_fill(pointer, 100, 1);

    int passed = test_heap_verify(pointer, 100, 1);

    kfree(pointer);

    return passed && heap_check();
}

int test_heap_multiple_allocation(void)
{
    enum
    {
        COUNT = 16,
        SIZE = 48
    };

    void* pointers[COUNT];
    int passed = 1;

    for (uint32_t i = 0; i < COUNT; ++i)
    {
        pointers[i] = kmalloc(SIZE);

        if (!test_heap_aligned(pointers[i]))
        {
            passed = 0;
        }
        else
        {
            test_heap_fill(pointers[i], SIZE, (uint8_t)i);
        }
    }

    /* Overlapping blocks would have overwritten each other's pattern. */
    for (uint32_t i = 0; i < COUNT && passed; ++i)
    {
        passed = test_heap_verify(pointers[i], SIZE, (uint8_t)i);
    }

    for (uint32_t i = 0; i < COUNT; ++i)
    {
        kfree(pointers[i]);
    }

    return passed && heap_check();
}

int test_heap_allocation_sizes(void)
{
    const uint32_t sizes[] = {1, 15, 16, 17, 4095, 4096, 4097, 65536};
    enum
    {
        COUNT = sizeof(sizes) / sizeof(sizes[0])
    };

    void* pointers[COUNT];
    int passed = 1;

    for (uint32_t i = 0; i < COUNT; ++i)
    {
        pointers[i] = kmalloc(sizes[i]);

        if (!test_heap_aligned(pointers[i]))
        {
            passed = 0;
            continue;
        }

        test_heap_fill(pointers[i], sizes[i], (uint8_t)(i * 31));
    }

    for (uint32_t i = 0; i < COUNT && passed; ++i)
    {
        passed = test_heap_verify(pointers[i], sizes[i], (uint8_t)(i * 31));
    }

    for (uint32_t i = 0; i < COUNT; ++i)
    {
        kfree(pointers[i]);
    }

    return passed && heap_check();
}

int test_heap_free_reuse(void)
{
    void* first = kmalloc(256);
    void* keep = kmalloc(64); /* stops first from merging away */

    if (first == 0 || keep == 0)
    {
        kfree(first);
        kfree(keep);
        return 0;
    }

    kfree(first);

    void* second = kmalloc(256);
    int passed = second == first;

    kfree(second);
    kfree(keep);

    return passed && heap_check();
}

int test_heap_coalescing(void)
{
    void* a = kmalloc(1024);
    void* b = kmalloc(1024);
    void* c = kmalloc(1024);
    void* guard = kmalloc(16); /* keeps the merged block bounded */

    if (a == 0 || b == 0 || c == 0 || guard == 0)
    {
        kfree(a);
        kfree(b);
        kfree(c);
        kfree(guard);
        return 0;
    }

    /* Free in an order that exercises merging both ways. */
    kfree(a);
    kfree(c);
    kfree(b);

    /*
     * a, b and c must now be one free block, so a request bigger than
     * any one of them fits exactly where a was.
     */
    void* big = kmalloc(3 * 1024);
    int passed = big == a;

    kfree(big);
    kfree(guard);

    return passed && heap_check();
}

int test_heap_realloc(void)
{
    uint8_t* pointer = (uint8_t*)kmalloc(64);

    if (pointer == 0)
    {
        return 0;
    }

    test_heap_fill(pointer, 64, 9);

    /* Grow: the original bytes must survive. */
    uint8_t* bigger = (uint8_t*)krealloc(pointer, 8192);

    if (bigger == 0)
    {
        kfree(pointer);
        return 0;
    }

    int passed = test_heap_verify(bigger, 64, 9);

    /* Shrink: stays in place and keeps the start. */
    uint8_t* smaller = (uint8_t*)krealloc(bigger, 32);

    passed = passed && smaller == bigger && test_heap_verify(smaller, 32, 9);

    kfree(smaller != 0 ? smaller : bigger);

    /* kcalloc must hand back zeroed memory. */
    uint8_t* zeroed = (uint8_t*)kcalloc(100, 4);

    if (zeroed == 0)
    {
        return 0;
    }

    for (uint32_t i = 0; i < 400; ++i)
    {
        if (zeroed[i] != 0)
        {
            passed = 0;
        }
    }

    kfree(zeroed);

    return passed && heap_check();
}

int test_heap_stress(void)
{
    enum
    {
        SLOTS = 64,
        ROUNDS = 2000
    };

    void* pointers[SLOTS] = {0};
    uint32_t sizes[SLOTS] = {0};
    uint32_t state = 12345;
    int passed = 1;

    /* Other blocks (thread stacks, for example) may already be in use. */
    heap_stats_t before;
    heap_get_stats(&before);

    for (uint32_t round = 0; round < ROUNDS && passed; ++round)
    {
        /* Small LCG: deterministic "random" slot and size. */
        state = state * 1103515245u + 12345u;
        uint32_t slot = (state >> 16) % SLOTS;

        if (pointers[slot] != 0)
        {
            if (!test_heap_verify(pointers[slot], sizes[slot], (uint8_t)slot))
            {
                passed = 0;
            }

            kfree(pointers[slot]);
            pointers[slot] = 0;
        }
        else
        {
            state = state * 1103515245u + 12345u;
            sizes[slot] = 1 + ((state >> 16) % 3000);

            pointers[slot] = kmalloc(sizes[slot]);

            if (!test_heap_aligned(pointers[slot]))
            {
                passed = 0;
            }
            else
            {
                test_heap_fill(pointers[slot], sizes[slot], (uint8_t)slot);
            }
        }

        if ((round % 250) == 0 && !heap_check())
        {
            passed = 0;
        }
    }

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
    {
        if (pointers[slot] != 0)
        {
            if (!test_heap_verify(pointers[slot], sizes[slot], (uint8_t)slot))
            {
                passed = 0;
            }

            kfree(pointers[slot]);
        }
    }

    heap_stats_t stats;
    heap_get_stats(&stats);

    /* Everything this test took was given back. */
    return passed && heap_check() && stats.used_blocks == before.used_blocks &&
           stats.used_bytes == before.used_bytes;
}

int test_heap_out_of_memory(void)
{
    heap_stats_t before;
    heap_get_stats(&before);

    /* Bigger than the whole heap may ever grow: must fail cleanly. */
    void* too_big = kmalloc(before.heap_limit + 1);
    void* zero = kmalloc(0);

    heap_stats_t after;
    heap_get_stats(&after);

    return too_big == 0 && zero == 0 && after.heap_size == before.heap_size && heap_check();
}
