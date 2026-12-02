#include "kernel_test.h"

#include "kernel_test_results.h"

#include "tests/kernel_test_memory.h"
#include "tests/kernel_test_pmm_basic.h"
#include "tests/kernel_test_pmm_advanced.h"
#include "tests/kernel_test_heap.h"
#include "tests/kernel_test_heap_advanced.h"
#include "tests/kernel_test_interrupts.h"
#include "ui/kernel_test_ui.h"

#include "../interrupts/irq.h"

#include "keyboard.h"

static kernel_test_results_t kernel_test_results;

static void kernel_test_render_page(
    uint16_t page
)
{
    kernel_test_ui_render_page(page);

    if (page == 1)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Memory Tests");

        kernel_test_ui_test(
            "Page allocation",
            kernel_test_results.page_allocation
        );

        kernel_test_ui_test(
            "Reserved memory",
            kernel_test_results.reserved_memory
        );

        kernel_test_ui_test(
            "Multiple allocation",
            kernel_test_results.multiple_page_allocation
        );

        kernel_test_ui_test(
            "Multiple page reuse",
            kernel_test_results.multiple_page_reuse
        );

        kernel_test_ui_test(
            "Invalid page free",
            kernel_test_results.invalid_page_free
        );

        kernel_test_ui_test(
            "Page fragmentation",
            kernel_test_results.page_fragmentation
        );

        kernel_test_ui_test(
            "PMM stress",
            kernel_test_results.pmm_stress
        );

        kernel_test_ui_test(
            "Heap allocation",
            kernel_test_results.heap_allocation
        );

        kernel_test_ui_test(
            "Heap multiple allocation",
            kernel_test_results.heap_multiple_allocation
        );

        kernel_test_ui_test(
            "Heap allocation sizes",
            kernel_test_results.heap_allocation_sizes
        );

        kernel_test_ui_test(
            "Heap exhaustion",
            kernel_test_results.heap_exhaustion
        );

        kernel_test_ui_test(
            "Timer IRQ0",
            kernel_test_results.timer_irq
        );

        if (irq_get_count(1) > 0)
        {
            kernel_test_ui_test(
                "Keyboard IRQ1",
                1
            );
        }

        kernel_test_ui_status("All tests completed");
    }
    else if (page == 2 || page == 3)
    {
        uint16_t start_index =
            page == 2 ? 0 : 16;

        uint16_t end_index =
            start_index + 16;

        uint16_t region_count =
            kernel_test_get_memory_map_count();

        if (end_index > region_count)
        {
            end_index = region_count;
        }

        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("E820 Memory Map");

        kernel_test_ui_count(
            "Memory Regions",
            region_count
        );

        for (uint16_t i = start_index;
             i < end_index;
             ++i)
        {
            memory_region_t region;

            kernel_test_get_memory_region(
                i,
                &region
            );

            kernel_test_ui_memory_region(
                i,
                i - start_index,
                &region
            );
        }

        kernel_test_ui_status("Memory map displayed");
    }
}

void kernel_test_run(void)
{
    kernel_test_ui_init();

    kernel_test_results.page_allocation =
        test_page_allocation();

    kernel_test_results.reserved_memory =
        test_reserved_memory();

    kernel_test_results.multiple_page_allocation =
        test_multiple_page_allocation();

    kernel_test_results.multiple_page_reuse =
        test_multiple_page_reuse();

    kernel_test_results.invalid_page_free =
        test_invalid_page_free();

    kernel_test_results.page_fragmentation =
        test_page_fragmentation();

    kernel_test_results.pmm_stress =
        test_pmm_stress();

    kernel_test_results.heap_allocation =
        test_heap_allocation();

    kernel_test_results.heap_multiple_allocation =
        test_heap_multiple_allocation();

    kernel_test_results.heap_allocation_sizes =
        test_heap_allocation_sizes();

    kernel_test_results.heap_exhaustion =
        test_heap_exhaustion();

    kernel_test_results.timer_irq =
        kernel_test_timer_irq();

    uint16_t current_page = 1;

    kernel_test_render_page(current_page);

    while (1)
    {
        if (keyboard_has_data())
        {
            unsigned char scancode =
                keyboard_read_scancode();

            keyboard_update_state(scancode);

            if (keyboard_is_arrow_down(scancode) &&
                !keyboard_is_release(scancode))
            {
                if (current_page < 3)
                {
                    current_page++;

                    kernel_test_render_page(
                        current_page
                    );
                }
            }

            if (keyboard_is_arrow_up(scancode) &&
                !keyboard_is_release(scancode))
            {
                if (current_page > 1)
                {
                    current_page--;

                    kernel_test_render_page(
                        current_page
                    );
                }
            }
        }
    }
}
