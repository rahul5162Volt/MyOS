#include "kernel_test_memory.h"

#include <stdint.h>

#include "../ui/kernel_test_ui.h"
#include "../ui/kernel_test_ui_config.h"
#include "memory_map.h"
#include "vm_layout.h"

uint16_t kernel_test_get_memory_map_count(void)
{
    return *(const uint16_t*)PHYS_TO_VIRT(0xAFF0);
}

void kernel_test_get_memory_region(uint16_t index, memory_region_t* region)
{
    const memory_region_t* memory_map = (const memory_region_t*)PHYS_TO_VIRT(0xA000);

    *region = memory_map[index];
}

int test_diagnostics_pages(void)
{
    const uint16_t second = KERNEL_TEST_E820_PAGE + 1;
    const uint16_t full = KERNEL_TEST_E820_ROWS;

    return kernel_test_ui_page_hidden(second, full) &&
           !kernel_test_ui_page_hidden(second, full + 1) &&
           !kernel_test_ui_page_hidden(KERNEL_TEST_E820_PAGE, full) &&
           kernel_test_ui_page_number(second + 1, full) == second &&
           kernel_test_ui_page_number(second + 1, full + 1) == second + 1;
}
