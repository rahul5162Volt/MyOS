#include "memory_pmm.h"
#include "memory_bitmap.h"
#include "memory.h"

void* memory_allocate_page(void)
{
    for (uint32_t page = 0;
         page < MEMORY_MAX_PAGES;
         ++page)
    {
        if (!memory_bitmap_is_used(page) &&
            !memory_bitmap_is_reserved(page))
        {
            memory_bitmap_mark_used(page);

            return (void*)(
                (uintptr_t)page *
                MEMORY_PAGE_SIZE
            );
        }
    }

    return 0;
}

void memory_free_page(void* address)
{
    if (address == 0)
    {
        return;
    }

    uintptr_t physical_address =
        (uintptr_t)address;

    if ((physical_address %
         MEMORY_PAGE_SIZE) != 0)
    {
        return;
    }

    uint32_t page =
        (uint32_t)(
            physical_address /
            MEMORY_PAGE_SIZE
        );

    if (page >= MEMORY_MAX_PAGES)
    {
        return;
    }

    if (memory_bitmap_is_reserved(page))
    {
        return;
    }

    memory_bitmap_mark_free(page);
}

int memory_is_page_available(void* address)
{
    if (address == 0)
    {
        return 0;
    }

    uintptr_t physical_address =
        (uintptr_t)address;

    if ((physical_address %
         MEMORY_PAGE_SIZE) != 0)
    {
        return 0;
    }

    uint32_t page =
        (uint32_t)(
            physical_address /
            MEMORY_PAGE_SIZE
        );

    if (page >= MEMORY_MAX_PAGES)
    {
        return 0;
    }

    return !memory_bitmap_is_used(page) &&
        !memory_bitmap_is_reserved(page);
}
