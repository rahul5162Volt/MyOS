#include "memory.h"
#include "memory_bitmap.h"
#include "memory_region.h"
#include "vm_layout.h"

extern unsigned char kernel_end;

#define MEMORY_REGION_USABLE 1

#define MEMORY_LOW_END        0x00100000ULL
#define MEMORY_4GIB           0x100000000ULL

/* Kernel stack: top 0x90000, one guard page reserved below it. */
#define MEMORY_STACK_BASE     0x0008F000
#define MEMORY_STACK_SIZE     0x00002000

/* Page bitmaps go in usable RAM above 1 MiB (and below 768 MiB). */
#define MEMORY_BITMAP_MIN_ADDRESS MEMORY_LOW_END

static uint64_t memory_usable_end;
static uint64_t memory_bitmap_address;
static uint32_t memory_bitmap_size;

static uint64_t memory_align_up(uint64_t address)
{
    return (address + MEMORY_PAGE_SIZE - 1) &
           ~(uint64_t)(MEMORY_PAGE_SIZE - 1);
}

static uint64_t memory_region_end(const memory_region_t* region)
{
    uint64_t end = region->base + region->length;

    /* Clamp to 4 GiB and guard against overflow. */
    if (end < region->base || end > MEMORY_4GIB)
    {
        end = MEMORY_4GIB;
    }

    return end;
}

/*
 * Finds page-aligned room for `size` bytes inside a usable region, at
 * or above MEMORY_BITMAP_MIN_ADDRESS. Returns 0 if there is none.
 */
static uint64_t memory_find_storage(
    const memory_region_t* regions,
    uint32_t region_count,
    uint32_t size
)
{
    for (uint32_t i = 0; i < region_count; ++i)
    {
        const memory_region_t* region = &regions[i];

        if (region->type != MEMORY_REGION_USABLE || region->length == 0)
        {
            continue;
        }

        uint64_t start = region->base;
        uint64_t end = memory_region_end(region);

        if (start < MEMORY_BITMAP_MIN_ADDRESS)
        {
            start = MEMORY_BITMAP_MIN_ADDRESS;
        }

        /* The kernel reaches the bitmaps through the direct map. */
        if (end > KERNEL_DIRECT_MAP_PHYSICAL_LIMIT)
        {
            end = KERNEL_DIRECT_MAP_PHYSICAL_LIMIT;
        }

        start = memory_align_up(start);

        if (start < end && end - start >= size)
        {
            return start;
        }
    }

    return 0;
}

int memory_initialize(
    const memory_region_t* regions,
    uint32_t region_count
)
{
    if (regions == 0 || region_count == 0)
    {
        return 0;
    }

    /*
     * Size the bitmaps to the top of usable RAM.
     */
    memory_usable_end = 0;

    for (uint32_t i = 0; i < region_count; ++i)
    {
        if (regions[i].type == MEMORY_REGION_USABLE &&
            regions[i].length != 0 &&
            regions[i].base < MEMORY_4GIB)
        {
            uint64_t end = memory_region_end(&regions[i]);

            if (end > memory_usable_end)
            {
                memory_usable_end = end;
            }
        }
    }

    uint32_t page_count =
        (uint32_t)(memory_align_up(memory_usable_end) / MEMORY_PAGE_SIZE);

    memory_bitmap_size = memory_bitmap_storage_size(page_count);

    memory_bitmap_address =
        memory_find_storage(regions, region_count, memory_bitmap_size);

    if (memory_bitmap_address == 0)
    {
        return 0;
    }

    /* Every page starts used; nothing reserved yet. */
    memory_bitmap_initialize(
        PHYS_TO_VIRT(memory_bitmap_address),
        page_count
    );

    /*
     * Pass 1: free every usable region.
     * Pass 2: reserve every non-usable region.
     *
     * Two passes make the result independent of the order the BIOS
     * lists overlapping regions in: reserved always wins.
     */
    for (uint32_t i = 0; i < region_count; ++i)
    {
        if (regions[i].type == MEMORY_REGION_USABLE &&
            regions[i].length != 0)
        {
            memory_mark_region_free(regions[i].base, regions[i].length);
        }
    }

    for (uint32_t i = 0; i < region_count; ++i)
    {
        if (regions[i].type != MEMORY_REGION_USABLE &&
            regions[i].length != 0)
        {
            memory_reserve_region(regions[i].base, regions[i].length);
        }
    }

    /* Never allocate the first 1 MiB (BIOS, bootloader, kernel, stack). */
    memory_reserve_region(0, MEMORY_LOW_END);

    /* The kernel and its .bss (below 1 MiB today, but be explicit). */
    memory_reserve_region(0, memory_align_up(VIRT_TO_PHYS(&kernel_end)));

    memory_reserve_region(MEMORY_STACK_BASE, MEMORY_STACK_SIZE);

    memory_reserve_region(memory_bitmap_address, memory_bitmap_size);

    return 1;
}

uint64_t memory_get_usable_end(void)
{
    return memory_usable_end;
}

uint32_t memory_get_total_pages(void)
{
    return memory_bitmap_page_count();
}

uint32_t memory_get_free_pages(void)
{
    uint32_t free_pages = 0;
    uint32_t page_count = memory_bitmap_page_count();

    for (uint32_t page = 0; page < page_count; ++page)
    {
        if (!memory_bitmap_is_used(page))
        {
            ++free_pages;
        }
    }

    return free_pages;
}
