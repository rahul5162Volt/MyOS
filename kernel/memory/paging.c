#include "paging.h"

#include "memory.h"
#include "string.h"

#define PAGING_ENTRIES      1024
#define PAGING_FRAME_MASK   0xFFFFF000u
#define PAGING_FLAGS_MASK   0x00000FFFu

#define PAGING_CR0_PG 0x80000000u
#define PAGING_CR0_WP 0x00010000u

/*
 * Page directory and tables come from the physical page allocator.
 * They live in identity-mapped RAM, so their physical address is also
 * the address the kernel uses to edit them once paging is on.
 */
static uint32_t* paging_directory;
static int paging_enabled;

static uint32_t paging_directory_index(uint32_t virtual_address)
{
    return virtual_address >> 22;
}

static uint32_t paging_table_index(uint32_t virtual_address)
{
    return (virtual_address >> 12) & 0x3FF;
}

static void paging_invalidate(uint32_t virtual_address)
{
    if (paging_enabled)
    {
        __asm__ volatile ("invlpg (%0)" :: "r"(virtual_address) : "memory");
    }
}

static uint32_t* paging_get_table(uint32_t virtual_address, int create, uint32_t flags)
{
    uint32_t* entry = &paging_directory[paging_directory_index(virtual_address)];

    if (*entry & PAGE_PRESENT)
    {
        /* A user mapping needs PAGE_USER at the directory level too. */
        if (flags & PAGE_USER)
        {
            *entry |= PAGE_USER;
        }

        return (uint32_t*)(uintptr_t)(*entry & PAGING_FRAME_MASK);
    }

    if (!create)
    {
        return 0;
    }

    uint32_t* table = (uint32_t*)memory_allocate_page();

    if (table == 0)
    {
        return 0;
    }

    memset(table, 0, MEMORY_PAGE_SIZE);

    /*
     * Directory entries are permissive; the page-table entries decide
     * the real access rights.
     */
    *entry = (uint32_t)(uintptr_t)table | PAGE_PRESENT | PAGE_WRITABLE |
             (flags & PAGE_USER);

    return table;
}

int paging_map_page(uint32_t virtual_address, uint32_t physical_address, uint32_t flags)
{
    if (paging_directory == 0 ||
        (virtual_address & PAGING_FLAGS_MASK) != 0 ||
        (physical_address & PAGING_FLAGS_MASK) != 0)
    {
        return 0;
    }

    uint32_t* table = paging_get_table(virtual_address, 1, flags);

    if (table == 0)
    {
        return 0;
    }

    table[paging_table_index(virtual_address)] =
        physical_address | (flags & PAGING_FLAGS_MASK) | PAGE_PRESENT;

    paging_invalidate(virtual_address);

    return 1;
}

int paging_identity_map_range(uint32_t base, uint32_t size, uint32_t flags)
{
    if (size == 0)
    {
        return 1;
    }

    uint64_t start = base & PAGING_FRAME_MASK;
    uint64_t end = (uint64_t)base + size;

    for (uint64_t address = start; address < end; address += MEMORY_PAGE_SIZE)
    {
        if (!paging_map_page((uint32_t)address, (uint32_t)address, flags))
        {
            return 0;
        }
    }

    return 1;
}

void paging_unmap_page(uint32_t virtual_address)
{
    if (paging_directory == 0)
    {
        return;
    }

    virtual_address &= PAGING_FRAME_MASK;

    uint32_t* table = paging_get_table(virtual_address, 0, 0);

    if (table == 0)
    {
        return;
    }

    table[paging_table_index(virtual_address)] = 0;

    paging_invalidate(virtual_address);
}

int paging_translate(uint32_t virtual_address, uint32_t* physical_address)
{
    if (paging_directory == 0)
    {
        return 0;
    }

    uint32_t* table = paging_get_table(virtual_address, 0, 0);

    if (table == 0)
    {
        return 0;
    }

    uint32_t entry = table[paging_table_index(virtual_address)];

    if (!(entry & PAGE_PRESENT))
    {
        return 0;
    }

    if (physical_address != 0)
    {
        *physical_address =
            (entry & PAGING_FRAME_MASK) | (virtual_address & PAGING_FLAGS_MASK);
    }

    return 1;
}

int paging_is_enabled(void)
{
    return paging_enabled;
}

int paging_initialize(uint64_t ram_end)
{
    paging_directory = (uint32_t*)memory_allocate_page();

    if (paging_directory == 0)
    {
        return 0;
    }

    memset(paging_directory, 0, MEMORY_PAGE_SIZE);

    if (ram_end > 0xFFFFF000ULL)
    {
        ram_end = 0xFFFFF000ULL;
    }

    /*
     * Identity-map RAM, skipping page 0 so null pointers fault.
     */
    uint32_t start = MEMORY_PAGE_SIZE;
    uint32_t size = (uint32_t)ram_end - start;

    if (!paging_identity_map_range(start, size, PAGE_WRITABLE))
    {
        return 0;
    }

    __asm__ volatile ("mov %0, %%cr3" :: "r"(paging_directory) : "memory");

    uint32_t cr0;

    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= PAGING_CR0_PG | PAGING_CR0_WP;
    __asm__ volatile ("mov %0, %%cr0" :: "r"(cr0) : "memory");

    paging_enabled = 1;

    return 1;
}
