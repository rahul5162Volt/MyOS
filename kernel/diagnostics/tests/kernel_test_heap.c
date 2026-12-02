#include "heap.h"
#include "memory.h"

int test_heap_allocation(void)
{
    void* allocation;

    allocation = memory_allocate(100);

    if (allocation == 0)
    {
        return 0;
    }

    if (((uintptr_t)allocation %
        MEMORY_PAGE_SIZE) != 0)
    {
        memory_free(allocation);
        return 0;
    }

    memory_free(allocation);

    return 1;
}
