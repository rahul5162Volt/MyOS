#include "paging.h"

#include <cpuid.h>

#include "cpu.h"
#include "memory.h"
#include "string.h"
#include "vm_layout.h"

#define PAGING_ENTRIES      1024
#define PAGING_USER_ENTRIES (USER_SPACE_END >> 22)
#define PAGING_FRAME_MASK   0xFFFFF000u
#define PAGING_FLAGS_MASK   0x00000FFFu

#define PAGING_LARGE_PAGE   0x80u /* in a directory entry */
#define PAGING_LARGE_SIZE   0x00400000u
#define PAGING_CR4_PSE      0x00000010u
#define PAGING_CPUID_PSE36  (1u << 17)
#define PAGING_PHYSICAL_TOP (1ull << 40) /* as far as PSE-36 reaches */

#define PAGING_CR0_PG 0x80000000u
#define PAGING_CR0_WP 0x00010000u

/*
 * Page directory and tables come from the physical page allocator,
 * always below 768 MiB, so the kernel edits them through the direct
 * map (PHYS_TO_VIRT).
 */
static uint32_t* paging_directory;
static uint32_t paging_directory_physical;
static int paging_enabled;

/* Next free address in the device-memory window. */
static uint32_t paging_mmio_next = KERNEL_MMIO_BASE;

static void* paging_allocate_table_page(void)
{
    void* physical = memory_allocate_page_below(KERNEL_DIRECT_MAP_PHYSICAL_LIMIT);

    if (physical != 0)
    {
        memset(PHYS_TO_VIRT(physical), 0, MEMORY_PAGE_SIZE);
    }

    return physical;
}

static uint32_t paging_directory_index(uintptr_t virtual_address)
{
    return virtual_address >> 22;
}

static uint32_t paging_table_index(uintptr_t virtual_address)
{
    return (virtual_address >> 12) & 0x3FF;
}

static void paging_invalidate(uintptr_t virtual_address)
{
    if (paging_enabled)
    {
        __asm__ volatile("invlpg (%0)" ::"r"(virtual_address) : "memory");
    }
}

static uint32_t* paging_get_table(uintptr_t virtual_address, int create, uint32_t flags)
{
    uint32_t* entry = &paging_directory[paging_directory_index(virtual_address)];

    /* A 4 MiB device page has no table behind it. */
    if (*entry & PAGING_LARGE_PAGE)
    {
        return 0;
    }

    if (*entry & PAGE_PRESENT)
    {
        /* A user mapping needs PAGE_USER at the directory level too. */
        if (flags & PAGE_USER)
        {
            *entry |= PAGE_USER;
        }

        return (uint32_t*)PHYS_TO_VIRT(*entry & PAGING_FRAME_MASK);
    }

    if (!create)
    {
        return 0;
    }

    void* table_physical = paging_allocate_table_page();

    if (table_physical == 0)
    {
        return 0;
    }

    /*
     * Directory entries are permissive; the page-table entries decide
     * the real access rights.
     */
    *entry =
        (uint32_t)(uintptr_t)table_physical | PAGE_PRESENT | PAGE_WRITABLE | (flags & PAGE_USER);

    return (uint32_t*)PHYS_TO_VIRT(table_physical);
}

int paging_map_page(uintptr_t virtual_address, uintptr_t physical_address, uint32_t flags)
{
    if (paging_directory == 0 || (virtual_address & PAGING_FLAGS_MASK) != 0 ||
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

int paging_map_range(uintptr_t virtual_address, uintptr_t physical_address, uint32_t size,
                     uint32_t flags)
{
    if ((virtual_address & PAGING_FLAGS_MASK) != (physical_address & PAGING_FLAGS_MASK))
    {
        return 0;
    }

    uint64_t offset = virtual_address & PAGING_FLAGS_MASK;
    uint64_t pages = (offset + size + MEMORY_PAGE_SIZE - 1) / MEMORY_PAGE_SIZE;

    virtual_address &= PAGING_FRAME_MASK;
    physical_address &= PAGING_FRAME_MASK;

    for (uint64_t page = 0; page < pages; ++page)
    {
        uint32_t step = (uint32_t)(page * MEMORY_PAGE_SIZE);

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

    uint32_t offset = physical_address & PAGING_FLAGS_MASK;
    uint64_t span = ((uint64_t)offset + size + MEMORY_PAGE_SIZE - 1) & ~(uint64_t)PAGING_FLAGS_MASK;

    if (span > KERNEL_MMIO_END - paging_mmio_next)
    {
        return 0;
    }

    uint32_t virtual_base = paging_mmio_next;

    if (!paging_map_range(virtual_base + offset, physical_address, size, flags))
    {
        return 0;
    }

    paging_mmio_next += (uint32_t)span;

    return (void*)(uintptr_t)(virtual_base + offset);
}

void* paging_map_device_above_4g(uint64_t physical_address, uint32_t size, uint32_t flags)
{
    unsigned int a;
    unsigned int b;
    unsigned int c;
    unsigned int d;
    uint32_t offset = (uint32_t)physical_address & (PAGING_LARGE_SIZE - 1);

    if (physical_address + size <= (1ull << 32))
    {
        return paging_map_device((uint32_t)physical_address, size, flags);
    }

    if (size == 0 || size > PAGING_LARGE_SIZE - offset ||
        physical_address + size > PAGING_PHYSICAL_TOP || !__get_cpuid(1, &a, &b, &c, &d) ||
        !(d & PAGING_CPUID_PSE36))
    {
        return 0;
    }

    uint32_t base = (paging_mmio_next + PAGING_LARGE_SIZE - 1) & ~(PAGING_LARGE_SIZE - 1);

    if (base < paging_mmio_next || base > KERNEL_MMIO_END - PAGING_LARGE_SIZE)
    {
        return 0;
    }

    uint32_t cr4;

    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    __asm__ volatile("mov %0, %%cr4" ::"r"(cr4 | PAGING_CR4_PSE) : "memory");

    /* Address bits 32-39 go in bits 13-20 of the entry. */
    paging_directory[paging_directory_index(base)] =
        ((uint32_t)physical_address & ~(PAGING_LARGE_SIZE - 1)) |
        ((uint32_t)(physical_address >> 32) << 13) | PAGING_LARGE_PAGE | PAGE_PRESENT |
        (flags & (PAGE_WRITABLE | PAGE_WRITE_THROUGH | PAGE_CACHE_DISABLE));
    paging_invalidate(base);
    paging_mmio_next = base + PAGING_LARGE_SIZE;

    return (void*)(uintptr_t)(base + offset);
}

void paging_unmap_page(uintptr_t virtual_address)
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

int paging_translate(uintptr_t virtual_address, uintptr_t* physical_address)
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
        *physical_address = (entry & PAGING_FRAME_MASK) | (virtual_address & PAGING_FLAGS_MASK);
    }

    return 1;
}

int paging_is_enabled(void)
{
    return paging_enabled;
}

uintptr_t paging_get_directory_physical(void)
{
    return paging_directory_physical;
}

int paging_initialize(uint64_t ram_end)
{
    void* directory_physical = paging_allocate_table_page();

    if (directory_physical == 0)
    {
        return 0;
    }

    paging_directory_physical = (uint32_t)(uintptr_t)directory_physical;
    paging_directory = (uint32_t*)PHYS_TO_VIRT(directory_physical);

    /*
     * Give every kernel-half directory entry (0xC0000000 and up) its
     * page table now. Later address spaces copy these entries, so the
     * kernel half stays shared even when it grows.
     */
    for (uint32_t address = KERNEL_VIRTUAL_BASE; address != 0; address += 0x00400000u)
    {
        if (paging_get_table(address, 1, 0) == 0)
        {
            return 0;
        }
    }

    /*
     * Direct map: physical [0, min(RAM end, 768 MiB)) at 0xC0000000.
     * The lower 3 GiB stay unmapped, so null and other stray low
     * pointers fault.
     */
    uint64_t direct_end = ram_end;

    if (direct_end > KERNEL_DIRECT_MAP_PHYSICAL_LIMIT)
    {
        direct_end = KERNEL_DIRECT_MAP_PHYSICAL_LIMIT;
    }

    if (!paging_map_range(KERNEL_VIRTUAL_BASE, 0, (uint32_t)direct_end, PAGE_WRITABLE))
    {
        return 0;
    }

    /* Leaves the boot directory (and its low identity map) behind. */
    __asm__ volatile("mov %0, %%cr3" ::"r"(paging_directory_physical) : "memory");

    uint32_t cr0;

    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= PAGING_CR0_PG | PAGING_CR0_WP;
    __asm__ volatile("mov %0, %%cr0" ::"r"(cr0) : "memory");

    paging_enabled = 1;

    return 1;
}

/* ---------------------------------------------------------------- */

/* The page allocator has no lock of its own, and threads preempt. */
static void* paging_allocate_table_page_locked(void)
{
    uint32_t flags = cpu_irq_save();
    void* page = paging_allocate_table_page();
    cpu_irq_restore(flags);

    return page;
}

static void paging_free_physical(uintptr_t physical_address)
{
    uint32_t flags = cpu_irq_save();
    memory_free_page((void*)(uintptr_t)physical_address);
    cpu_irq_restore(flags);
}

uintptr_t paging_create_address_space(void)
{
    if (paging_directory == 0)
    {
        return 0;
    }

    void* physical = paging_allocate_table_page_locked();

    if (physical == 0)
    {
        return 0;
    }

    uint32_t* directory = (uint32_t*)PHYS_TO_VIRT(physical);

    /*
     * The kernel-half entries never change after paging_initialize, so
     * a copy shares all present and future kernel mappings.
     */
    for (uint32_t i = PAGING_USER_ENTRIES; i < PAGING_ENTRIES; ++i)
    {
        directory[i] = paging_directory[i];
    }

    return (uint32_t)(uintptr_t)physical;
}

int paging_map_user_page(uintptr_t directory, uintptr_t virtual_address, uintptr_t physical_address,
                         uint32_t flags)
{
    if (directory == 0 || directory == paging_directory_physical ||
        virtual_address >= USER_SPACE_END || (virtual_address & PAGING_FLAGS_MASK) != 0 ||
        (physical_address & PAGING_FLAGS_MASK) != 0)
    {
        return 0;
    }

    uint32_t* entry =
        &((uint32_t*)PHYS_TO_VIRT(directory))[paging_directory_index(virtual_address)];

    if (!(*entry & PAGE_PRESENT))
    {
        void* table = paging_allocate_table_page_locked();

        if (table == 0)
        {
            return 0;
        }

        *entry = (uint32_t)(uintptr_t)table | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
    }

    uint32_t* table = (uint32_t*)PHYS_TO_VIRT(*entry & PAGING_FRAME_MASK);
    uint32_t index = paging_table_index(virtual_address);

    if (table[index] & PAGE_PRESENT)
    {
        return 0;
    }

    /* Not present before, so no stale TLB entry to flush. */
    table[index] = physical_address | (flags & PAGING_FLAGS_MASK) | PAGE_PRESENT | PAGE_USER;

    return 1;
}

int paging_translate_user(uintptr_t directory, uintptr_t virtual_address,
                          uintptr_t* physical_address)
{
    if (directory == 0 || virtual_address >= USER_SPACE_END)
    {
        return 0;
    }

    uint32_t entry =
        ((const uint32_t*)PHYS_TO_VIRT(directory))[paging_directory_index(virtual_address)];

    if (!(entry & PAGE_PRESENT))
    {
        return 0;
    }

    entry = ((const uint32_t*)PHYS_TO_VIRT(entry &
                                           PAGING_FRAME_MASK))[paging_table_index(virtual_address)];

    if (!(entry & PAGE_PRESENT))
    {
        return 0;
    }

    if (physical_address != 0)
    {
        *physical_address = (entry & PAGING_FRAME_MASK) | (virtual_address & PAGING_FLAGS_MASK);
    }

    return 1;
}

int paging_user_writable(uintptr_t directory, uintptr_t virtual_address)
{
    if (!paging_translate_user(directory, virtual_address, 0))
    {
        return 0;
    }

    uint32_t entry =
        ((const uint32_t*)PHYS_TO_VIRT(directory))[paging_directory_index(virtual_address)];
    uint32_t page = ((const uint32_t*)PHYS_TO_VIRT(
        entry & PAGING_FRAME_MASK))[paging_table_index(virtual_address)];

    return (entry & page & PAGE_WRITABLE) != 0;
}

int paging_user_shared(uintptr_t directory, uintptr_t virtual_address)
{
    if (!paging_translate_user(directory, virtual_address, 0))
    {
        return 0;
    }

    uint32_t entry =
        ((const uint32_t*)PHYS_TO_VIRT(directory))[paging_directory_index(virtual_address)];

    return (((const uint32_t*)PHYS_TO_VIRT(
                entry & PAGING_FRAME_MASK))[paging_table_index(virtual_address)] &
            PAGE_SHARED) != 0;
}

static uint32_t paging_read_cr3(void)
{
    uint32_t cr3;

    __asm__ volatile("mov %%cr3, %0" : "=r"(cr3));

    return cr3;
}

void paging_destroy_address_space(uintptr_t directory)
{
    if (directory == 0 || directory == paging_directory_physical || directory == paging_read_cr3())
    {
        return;
    }

    const uint32_t* entries = (const uint32_t*)PHYS_TO_VIRT(directory);

    for (uint32_t i = 0; i < PAGING_USER_ENTRIES; ++i)
    {
        if (!(entries[i] & PAGE_PRESENT))
        {
            continue;
        }

        const uint32_t* table = (const uint32_t*)PHYS_TO_VIRT(entries[i] & PAGING_FRAME_MASK);

        for (uint32_t j = 0; j < PAGING_ENTRIES; ++j)
        {
            if ((table[j] & (PAGE_PRESENT | PAGE_SHARED)) == PAGE_PRESENT)
            {
                paging_free_physical(table[j] & PAGING_FRAME_MASK);
            }
        }

        paging_free_physical(entries[i] & PAGING_FRAME_MASK);
    }

    paging_free_physical(directory);
}

void paging_switch_directory(uintptr_t directory)
{
    if (directory != paging_read_cr3())
    {
        __asm__ volatile("mov %0, %%cr3" ::"r"(directory) : "memory");
    }
}
