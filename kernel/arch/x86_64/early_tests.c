#include "early_tests.h"

#include "kprintf.h"
#include "memory.h"
#include "paging.h"
#include "vm_layout.h"

#define TEST_PATTERN 0x5AC3A53C96F00F69ull

static unsigned tests_passed;
static unsigned tests_failed;

static void check(const char* name, int passed)
{
    kprintf("TEST %s: %s\n", name, passed ? "PASS" : "FAIL");

    if (passed)
    {
        ++tests_passed;
    }
    else
    {
        ++tests_failed;
    }
}

static int maps_to(uintptr_t virtual_address, uintptr_t expected)
{
    uintptr_t physical = 0;

    return paging_translate(virtual_address, &physical) && physical == expected;
}

static int long_mode_active(void)
{
    uint32_t low;
    uint32_t high;

    __asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(0xC0000080u));

    return (low & (1u << 10)) != 0 && sizeof(void*) == 8;
}

static void test_page_allocator(void)
{
    uint32_t free_before = memory_get_free_pages();
    void* first = memory_allocate_page();
    void* second = memory_allocate_page();

    check("pages_allocate", first != 0 && second != 0 && first != second);

    memory_free_page(first);
    memory_free_page(second);
    check("pages_free", memory_get_free_pages() == free_before);
}

static void test_map_and_unmap(void)
{
    uintptr_t page = (uintptr_t)memory_allocate_page();
    uintptr_t address = KERNEL_HEAP_BASE;

    int mapped = page != 0 && paging_map_page(address, page, PAGE_WRITABLE);

    check("paging_map", mapped && maps_to(address, page));

    if (!mapped)
    {
        return;
    }

    *(volatile uint64_t*)address = TEST_PATTERN;
    check("paging_write", *(volatile uint64_t*)PHYS_TO_VIRT(page) == TEST_PATTERN);

    paging_unmap_page(address);
    check("paging_unmap", !paging_translate(address, 0));

    memory_free_page((void*)page);
}

static void test_device(uintptr_t physical, uint32_t size)
{
    volatile uint32_t* pixels = paging_map_device(physical, size, PAGE_WRITABLE);

    int mapped = pixels != 0 && maps_to((uintptr_t)pixels, physical);

    check("paging_device", mapped);

    if (mapped)
    {
        pixels[0] = (uint32_t)TEST_PATTERN;
        check("framebuffer_write", pixels[0] == (uint32_t)TEST_PATTERN);
        pixels[0] = 0;
    }
}

void early_tests_run(uintptr_t framebuffer_physical, uint32_t framebuffer_size)
{
    check("long_mode", long_mode_active());
    check("higher_half", (uintptr_t)&early_tests_run >= KERNEL_VIRTUAL_BASE);
    check("null_unmapped", !paging_translate(0, 0));
    check("low_memory_unmapped", !paging_translate(0x10000, 0));
    check("direct_map", maps_to((uintptr_t)PHYS_TO_VIRT(0x100000), 0x100000));
    check("image_map", maps_to(KERNEL_VIRTUAL_BASE + 0x10000, 0x10000));

    test_page_allocator();
    test_map_and_unmap();
    test_device(framebuffer_physical, framebuffer_size);

    kprintf("TESTS DONE: %u passed, %u failed\n", tests_passed, tests_failed);
}
