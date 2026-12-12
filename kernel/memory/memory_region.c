#include "memory_region.h"
#include "memory_bitmap.h"
#include "memory.h"

#define MEMORY_PHYSICAL_LIMIT \
    (MEMORY_MAX_PHYSICAL_ADDRESS + 1ULL)

void memory_mark_region_free(
    uint64_t base,
    uint64_t length
)
{
    if (length == 0 || base >= MEMORY_PHYSICAL_LIMIT)
    {
        return;
    }

    if (length > MEMORY_PHYSICAL_LIMIT - base)
    {
        length = MEMORY_PHYSICAL_LIMIT - base;
    }

    uint64_t end = base + length;

    uint64_t start_page =
        base / MEMORY_PAGE_SIZE;

    if ((base % MEMORY_PAGE_SIZE) != 0)
    {
        ++start_page;
    }

    uint64_t end_page =
        end / MEMORY_PAGE_SIZE;

    /* Pages above the top of RAM aren't tracked. */
    if (end_page > memory_bitmap_page_count())
    {
        end_page = memory_bitmap_page_count();
    }

    for (uint64_t page = start_page;
         page < end_page;
         ++page)
    {
        memory_bitmap_mark_free((uint32_t)page);
    }
}

void memory_reserve_region(
    uint64_t base,
    uint64_t length
)
{
    if (length == 0 || base >= MEMORY_PHYSICAL_LIMIT)
    {
        return;
    }

    if (length > MEMORY_PHYSICAL_LIMIT - base)
    {
        length = MEMORY_PHYSICAL_LIMIT - base;
    }

    uint64_t end = base + length;

    uint64_t start_page =
        base / MEMORY_PAGE_SIZE;

    uint64_t end_page =
        end / MEMORY_PAGE_SIZE;

    if ((end % MEMORY_PAGE_SIZE) != 0)
    {
        ++end_page;
    }

    /* Pages above the top of RAM aren't tracked. */
    if (end_page > memory_bitmap_page_count())
    {
        end_page = memory_bitmap_page_count();
    }

    for (uint64_t page = start_page;
         page < end_page;
         ++page)
    {
        memory_bitmap_mark_used((uint32_t)page);
        memory_bitmap_mark_reserved((uint32_t)page);
    }
}
