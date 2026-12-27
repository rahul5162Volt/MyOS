#include "kernel_test_paging.h"

#include <stdint.h>

#include "heap.h"
#include "memory.h"
#include "paging.h"
#include "vm_layout.h"

extern unsigned char kernel_end;

/*
 * Finds a 4 KiB virtual page in the (empty) user half that nothing
 * maps yet, so the test never clobbers a real mapping.
 */
static uint32_t test_paging_find_free_virtual(void)
{
    for (uint32_t address = 0x40000000u; address < USER_SPACE_END;
         address += 0x00400000u)
    {
        if (!paging_translate(address, 0))
        {
            return address;
        }
    }

    return 0;
}

int test_paging_enabled(void)
{
    uint32_t cr0;

    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));

    return paging_is_enabled() && (cr0 & 0x80000000u) != 0;
}

int test_paging_higher_half(void)
{
    uint32_t esp;
    uint32_t cr3;

    __asm__ volatile ("mov %%esp, %0" : "=r"(esp));
    __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));

    uint32_t code = (uint32_t)(uintptr_t)&test_paging_higher_half;
    uint32_t data = (uint32_t)(uintptr_t)&kernel_end;

    void* block = kmalloc(16);
    uint32_t heap = (uint32_t)(uintptr_t)block;
    kfree(block);

    /*
     * Code, data and stack (boot stack or a thread stack in the heap)
     * all live in the top 1 GiB, and CR3 is the kernel directory, not
     * the boot one.
     */
    return code >= KERNEL_VIRTUAL_BASE &&
           data >= KERNEL_VIRTUAL_BASE &&
           esp >= KERNEL_VIRTUAL_BASE &&
           heap >= KERNEL_HEAP_BASE &&
           heap < KERNEL_HEAP_BASE + KERNEL_HEAP_SIZE &&
           cr3 == paging_get_directory_physical();
}

int test_paging_direct_map(void)
{
    const uint32_t physical_addresses[] =
    {
        0x00000000,                     /* first page                */
        0x00010000,                     /* kernel load address       */
        VIRT_TO_PHYS(&kernel_end),      /* end of kernel .bss        */
        0x0008F000,                     /* kernel stack              */
        0x00100000                      /* first page above 1 MiB    */
    };

    for (uint32_t i = 0;
         i < sizeof(physical_addresses) / sizeof(physical_addresses[0]);
         ++i)
    {
        uint32_t virtual_address =
            (uint32_t)(uintptr_t)PHYS_TO_VIRT(physical_addresses[i]);
        uint32_t physical;

        if (!paging_translate(virtual_address, &physical) ||
            physical != physical_addresses[i])
        {
            return 0;
        }
    }

    return 1;
}

int test_paging_lower_half_unmapped(void)
{
    /* The boot identity map is gone: null and old low addresses fault. */
    const uint32_t addresses[] =
    {
        0x00000000,
        0x00000FFF,
        0x00010000,     /* where the kernel used to run */
        0x00100000,
        0xBFFFF000      /* top page of the user half    */
    };

    for (uint32_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); ++i)
    {
        if (paging_translate(addresses[i], 0))
        {
            return 0;
        }
    }

    return 1;
}

int test_paging_map_unmap(void)
{
    /* Below 768 MiB, so it can also be read through the direct map. */
    void* physical_page =
        memory_allocate_page_below(KERNEL_DIRECT_MAP_PHYSICAL_LIMIT);

    if (physical_page == 0)
    {
        return 0;
    }

    uint32_t physical_address = (uint32_t)(uintptr_t)physical_page;
    volatile uint32_t* direct_page =
        (volatile uint32_t*)PHYS_TO_VIRT(physical_address);

    uint32_t virtual_address = test_paging_find_free_virtual();
    int passed = 0;

    if (virtual_address != 0 &&
        paging_map_page(virtual_address, physical_address,
                        PAGE_WRITABLE))
    {
        volatile uint32_t* virtual_page =
            (volatile uint32_t*)(uintptr_t)virtual_address;

        uint32_t translated = 0;

        /* Write through the new mapping, read through the direct map. */
        virtual_page[0] = 0xC0FFEE01u;
        virtual_page[1023] = 0x5A5AA5A5u;

        passed =
            paging_translate(virtual_address + 0x10, &translated) &&
            translated == physical_address + 0x10 &&
            direct_page[0] == 0xC0FFEE01u &&
            direct_page[1023] == 0x5A5AA5A5u;

        paging_unmap_page(virtual_address);

        if (paging_translate(virtual_address, 0))
        {
            passed = 0;
        }
    }

    memory_free_page(physical_page);

    return passed;
}
