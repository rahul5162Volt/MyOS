#include "heap.h"

#include "memory.h"

#define MEMORY_HEAP_START 0x00100000
#define MEMORY_HEAP_SIZE  0x00100000

static uint32_t memory_heap_offset;

void* memory_allocate(uint32_t size)
{
    uint32_t aligned_size;

    if (size == 0 || size > MEMORY_HEAP_SIZE)
    {
        return 0;
    }

    aligned_size =
        (size + MEMORY_PAGE_SIZE - 1) &
        ~(MEMORY_PAGE_SIZE - 1);

    if (memory_heap_offset > MEMORY_HEAP_SIZE ||
        aligned_size > MEMORY_HEAP_SIZE - memory_heap_offset)
    {
        return 0;
    }

    void* address =
        (void*)(MEMORY_HEAP_START +
                memory_heap_offset);

    memory_heap_offset += aligned_size;

    return address;
}

void memory_free(void* address)
{
    (void)address;
}
