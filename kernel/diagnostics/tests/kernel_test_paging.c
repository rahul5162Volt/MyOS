#include "kernel_test_paging.h"

#include <stdint.h>

#include "memory.h"
#include "paging.h"

/*
 * Finds a 4 KiB virtual page that nothing maps yet (above RAM, away
 * from the framebuffer), so the test never clobbers a real mapping.
 */
static uint32_t test_paging_find_free_virtual(void)
{
    for (uint32_t address = 0xC0000000u; address < 0xF0000000u;
         address += 0x00400000u)
    {
        if (!paging_translate(address, 0))
        {
            return address;
        }
    }

    return 0;
}

extern unsigned char kernel_end;

int test_paging_enabled(void)
{
    uint32_t cr0;

    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));

    return paging_is_enabled() && (cr0 & 0x80000000u) != 0;
}

int test_paging_identity_map(void)
{
    const uint32_t addresses[] =
    {
        0x00001000,                         /* first mapped page   */
        0x00010000,                         /* kernel load address */
        (uint32_t)(uintptr_t)&kernel_end,   /* end of kernel .bss  */
        0x0008F000,                         /* kernel stack        */
        0x00100000                          /* first page above 1 MiB */
    };

    for (uint32_t i = 0; i < sizeof(addresses) / sizeof(addresses[0]); ++i)
    {
        uint32_t physical;

        if (!paging_translate(addresses[i], &physical) ||
            physical != addresses[i])
        {
            return 0;
        }
    }

    return 1;
}

int test_paging_null_page_unmapped(void)
{
    return !paging_translate(0x00000000, 0) &&
           !paging_translate(0x00000FFF, 0);
}

int test_paging_map_unmap(void)
{
    volatile uint32_t* physical_page =
        (volatile uint32_t*)memory_allocate_page();

    if (physical_page == 0)
    {
        return 0;
    }

    uint32_t physical_address = (uint32_t)(uintptr_t)physical_page;
    uint32_t virtual_address = test_paging_find_free_virtual();
    int passed = 0;

    if (virtual_address != 0 &&
        paging_map_page(virtual_address, physical_address,
                        PAGE_WRITABLE))
    {
        volatile uint32_t* virtual_page =
            (volatile uint32_t*)(uintptr_t)virtual_address;

        uint32_t translated = 0;

        /* Write through the new mapping, read through the identity one. */
        virtual_page[0] = 0xC0FFEE01u;
        virtual_page[1023] = 0x5A5AA5A5u;

        passed =
            paging_translate(virtual_address + 0x10, &translated) &&
            translated == physical_address + 0x10 &&
            physical_page[0] == 0xC0FFEE01u &&
            physical_page[1023] == 0x5A5AA5A5u;

        paging_unmap_page(virtual_address);

        if (paging_translate(virtual_address, 0))
        {
            passed = 0;
        }
    }

    memory_free_page((void*)physical_page);

    return passed;
}
