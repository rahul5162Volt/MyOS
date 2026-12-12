#include "memory_pmm.h"
#include "memory_bitmap.h"
#include "memory.h"

/*
 * Lowest page that might be free. Allocation scans from here instead
 * of from page 0; freeing a lower page moves it back down.
 */
static uint32_t memory_next_free_hint;

static int memory_address_to_page(void* address, uint32_t* page)
{
    uintptr_t physical_address = (uintptr_t)address;

    if (address == 0 || (physical_address % MEMORY_PAGE_SIZE) != 0)
    {
        return 0;
    }

    *page = (uint32_t)(physical_address / MEMORY_PAGE_SIZE);

    return *page < memory_bitmap_page_count();
}

void* memory_allocate_page(void)
{
    uint32_t page_count = memory_bitmap_page_count();

    for (uint32_t page = memory_next_free_hint; page < page_count; ++page)
    {
        if (!memory_bitmap_is_used(page) &&
            !memory_bitmap_is_reserved(page))
        {
            memory_bitmap_mark_used(page);
            memory_next_free_hint = page + 1;

            return (void*)((uintptr_t)page * MEMORY_PAGE_SIZE);
        }
    }

    return 0;
}

void memory_free_page(void* address)
{
    uint32_t page;

    if (!memory_address_to_page(address, &page))
    {
        return;
    }

    if (memory_bitmap_is_reserved(page))
    {
        return;
    }

    memory_bitmap_mark_free(page);

    if (page < memory_next_free_hint)
    {
        memory_next_free_hint = page;
    }
}

int memory_is_page_available(void* address)
{
    uint32_t page;

    if (!memory_address_to_page(address, &page))
    {
        return 0;
    }

    return !memory_bitmap_is_used(page) &&
        !memory_bitmap_is_reserved(page);
}
