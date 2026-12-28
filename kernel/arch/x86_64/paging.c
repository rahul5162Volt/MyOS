/*
 * Four-level paging. For now the kernel's own mappings; address spaces
 * for programs (the rest of paging.h) come with them (#100).
 */

#include "paging.h"

#include "memory.h"
#include "string.h"
#include "vm_layout.h"

#define PAGING_ENTRIES    512
#define PAGING_FRAME_MASK 0x000FFFFFFFFFF000ull
#define PAGING_FLAGS_MASK 0xFFFull
#define PAGING_LARGE_PAGE 0x80ull
#define PAGING_LARGE_SIZE 0x200000ull

/* Levels of the walk: 0 is the page table, 3 the top (PML4). */
#define PAGING_TOP_LEVEL   3
#define PAGING_LARGE_LEVEL 1

/*
 * Tables come from the physical page allocator and are edited through
 * the direct map (PHYS_TO_VIRT).
 */
static uint64_t* paging_top;
static uintptr_t paging_top_physical;
static int paging_enabled;

/* Next free address in the device-memory window. */
static uintptr_t paging_mmio_next = KERNEL_MMIO_BASE;

/* The boot tables map 1 GiB: stay below it until ours are loaded. */
static uint64_t paging_table_limit = 0x40000000ull;

static uintptr_t paging_allocate_table_page(void)
{
    uintptr_t physical = (uintptr_t)memory_allocate_page_below(paging_table_limit);

    if (physical != 0)
    {
        memset(PHYS_TO_VIRT(physical), 0, MEMORY_PAGE_SIZE);
    }

    return physical;
}

static unsigned paging_index(uintptr_t virtual_address, int level)
{
    return (virtual_address >> (12 + 9 * level)) & (PAGING_ENTRIES - 1);
}

static void paging_invalidate(uintptr_t virtual_address)
{
    if (paging_enabled)
    {
        __asm__ volatile("invlpg (%0)" ::"r"(virtual_address) : "memory");
    }
}

/*
 * The entry for virtual_address at `level`, adding missing tables above
 * it if `create`. Returns 0 if a table is missing, out of memory, or a
 * large page is in the way.
 */
static uint64_t* paging_entry(uintptr_t virtual_address, int level, int create)
{
    uint64_t* table = paging_top;

    for (int current = PAGING_TOP_LEVEL; current > level; --current)
    {
        uint64_t* entry = &table[paging_index(virtual_address, current)];

        if (!(*entry & PAGE_PRESENT))
        {
            uintptr_t next = create ? paging_allocate_table_page() : 0;

            if (next == 0)
            {
                return 0;
            }

            /* Permissive; the last level decides the access rights. */
            *entry = next | PAGE_PRESENT | PAGE_WRITABLE;
        }
        else if (*entry & PAGING_LARGE_PAGE)
        {
            return 0;
        }

        table = (uint64_t*)PHYS_TO_VIRT(*entry & PAGING_FRAME_MASK);
    }

    return &table[paging_index(virtual_address, level)];
}

int paging_map_page(uintptr_t virtual_address, uintptr_t physical_address, uint32_t flags)
{
    if (paging_top == 0 || (virtual_address & PAGING_FLAGS_MASK) != 0 ||
        (physical_address & PAGING_FLAGS_MASK) != 0)
    {
        return 0;
    }

    uint64_t* entry = paging_entry(virtual_address, 0, 1);

    if (entry == 0)
    {
        return 0;
    }

    *entry = physical_address | (flags & PAGING_FLAGS_MASK) | PAGE_PRESENT;
    paging_invalidate(virtual_address);

    return 1;
}

int paging_map_range(uintptr_t virtual_address, uintptr_t physical_address, uint32_t size,
                     uint32_t flags)
{
    if ((virtual_address & PAGING_FLAGS_MASK) != (physical_address & PAGING_FLAGS_MASK))
    {
        return 0;
    }

    uint64_t offset = virtual_address & PAGING_FLAGS_MASK;
    uint64_t pages = (offset + size + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;

    virtual_address -= offset;
    physical_address -= offset;

    for (uint64_t page = 0; page < pages; ++page)
    {
        uint64_t step = page * MEMORY_PAGE_SIZE;

        if (!paging_map_page(virtual_address + step, physical_address + step, flags))
        {
            return 0;
        }
    }

    return 1;
}

void* paging_map_device(uintptr_t physical_address, uint32_t size, uint32_t flags)
{
    if (size == 0)
    {
        return 0;
    }

    uint64_t offset = physical_address & PAGING_FLAGS_MASK;
    uint64_t span = (offset + size + MEMORY_PAGE_SIZE - 1) & ~PAGING_FLAGS_MASK;

    if (span > KERNEL_MMIO_END - paging_mmio_next)
    {
        return 0;
    }

    uintptr_t virtual_address = paging_mmio_next + offset;

    if (!paging_map_range(virtual_address, physical_address, size, flags))
    {
        return 0;
    }

    paging_mmio_next += span;

    return (void*)virtual_address;
}

void paging_unmap_page(uintptr_t virtual_address)
{
    if (paging_top == 0)
    {
        return;
    }

    uint64_t* entry = paging_entry(virtual_address, 0, 0);

    if (entry != 0)
    {
        *entry = 0;
        paging_invalidate(virtual_address);
    }
}

int paging_translate(uintptr_t virtual_address, uintptr_t* physical_address)
{
    if (paging_top == 0)
    {
        return 0;
    }

    uint64_t page_size = MEMORY_PAGE_SIZE;
    const uint64_t* entry = paging_entry(virtual_address, 0, 0);

    if (entry == 0)
    {
        /* Perhaps a large page. */
        page_size = PAGING_LARGE_SIZE;
        entry = paging_entry(virtual_address, PAGING_LARGE_LEVEL, 0);

        if (entry == 0 || !(*entry & PAGING_LARGE_PAGE))
        {
            return 0;
        }
    }

    if (!(*entry & PAGE_PRESENT))
    {
        return 0;
    }

    if (physical_address != 0)
    {
        *physical_address =
            (*entry & PAGING_FRAME_MASK & ~(page_size - 1)) | (virtual_address & (page_size - 1));
    }

    return 1;
}

int paging_is_enabled(void)
{
    return paging_enabled;
}

uintptr_t paging_get_directory_physical(void)
{
    return paging_top_physical;
}

static int paging_map_large(uintptr_t virtual_address, uintptr_t physical_address)
{
    uint64_t* entry = paging_entry(virtual_address, PAGING_LARGE_LEVEL, 1);

    if (entry == 0)
    {
        return 0;
    }

    *entry = physical_address | PAGING_LARGE_PAGE | PAGE_WRITABLE | PAGE_PRESENT;

    return 1;
}

int paging_initialize(uint64_t ram_end)
{
    paging_top_physical = paging_allocate_table_page();

    if (paging_top_physical == 0)
    {
        return 0;
    }

    paging_top = (uint64_t*)PHYS_TO_VIRT(paging_top_physical);

    uint64_t direct_end =
        ram_end < KERNEL_DIRECT_MAP_PHYSICAL_LIMIT ? ram_end : KERNEL_DIRECT_MAP_PHYSICAL_LIMIT;

    for (uint64_t physical = 0; physical < direct_end; physical += PAGING_LARGE_SIZE)
    {
        if (!paging_map_large(KERNEL_DIRECT_MAP_BASE + physical, physical))
        {
            return 0;
        }
    }

    /* The kernel image, and nothing at all in the lower half. */
    if (!paging_map_large(KERNEL_VIRTUAL_BASE, 0))
    {
        return 0;
    }

    /*
     * The top-level entries of the heap and device windows exist from
     * now on, so later address spaces can share the kernel half.
     */
    if (paging_entry(KERNEL_HEAP_BASE, PAGING_TOP_LEVEL - 1, 1) == 0 ||
        paging_entry(KERNEL_MMIO_BASE, PAGING_TOP_LEVEL - 1, 1) == 0)
    {
        return 0;
    }

    __asm__ volatile("mov %0, %%cr3" ::"r"(paging_top_physical) : "memory");

    paging_table_limit = direct_end;
    paging_enabled = 1;

    return 1;
}
