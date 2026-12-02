#include "kernel_test_heap_advanced.h"

#include <stdint.h>

#include "heap.h"
#include "memory.h"

int test_heap_multiple_allocation(void)
{
    void* allocations[8];

    for (uint32_t i = 0; i < 8; ++i)
    {
        allocations[i] = memory_allocate(100);

        if (allocations[i] == 0)
        {
            return 0;
        }

        if (((uintptr_t)allocations[i] %
             MEMORY_PAGE_SIZE) != 0)
        {
            return 0;
        }
    }

    for (uint32_t i = 0; i < 8; ++i)
    {
        for (uint32_t j = i + 1; j < 8; ++j)
        {
            if (allocations[i] == allocations[j])
            {
                return 0;
            }
        }
    }

    return 1;
}

int test_heap_allocation_sizes(void)
{
    void* allocation1;
    void* allocation2;
    void* allocation3;

    allocation1 = memory_allocate(1);
    allocation2 = memory_allocate(4096);
    allocation3 = memory_allocate(4095);

    if (allocation1 == 0 ||
        allocation2 == 0 ||
        allocation3 == 0)
    {
        return 0;
    }

    if (((uintptr_t)allocation1 %
         MEMORY_PAGE_SIZE) != 0)
    {
        return 0;
    }

    if (((uintptr_t)allocation2 %
         MEMORY_PAGE_SIZE) != 0)
    {
        return 0;
    }

    if (((uintptr_t)allocation3 %
         MEMORY_PAGE_SIZE) != 0)
    {
        return 0;
    }

    if (allocation1 == allocation2 ||
        allocation1 == allocation3 ||
        allocation2 == allocation3)
    {
        return 0;
    }

    return 1;
}

int test_heap_exhaustion(void)
{
    uint32_t count = 0;

    while (memory_allocate(MEMORY_PAGE_SIZE) != 0)
    {
        ++count;

        if (count > 256)
        {
            return 0;
        }
    }

    return count == 244;
}
