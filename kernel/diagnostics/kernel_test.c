#include "kernel_test.h"

#include "kernel_test_results.h"

#include "tests/kernel_test_memory.h"
#include "tests/kernel_test_pmm_basic.h"
#include "tests/kernel_test_pmm_advanced.h"
#include "tests/kernel_test_heap.h"
#include "tests/kernel_test_interrupts.h"
#include "tests/kernel_test_paging.h"
#include "tests/kernel_test_scheduler.h"
#include "tests/kernel_test_process.h"
#include "tests/kernel_test_user.h"
#include "console/console.h"
#include "ui/kernel_test_ui.h"
#include "ui/kernel_test_ui_config.h"

#include "../interrupts/irq.h"

#include "keyboard.h"
#include "kprintf.h"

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
            "Heap free and reuse",
            kernel_test_results.heap_free_reuse
        );
        kernel_test_ui_test(
            "Heap coalescing",
            kernel_test_results.heap_coalescing
        );
        kernel_test_ui_test(
            "Heap realloc and calloc",
            kernel_test_results.heap_realloc
        );
        kernel_test_ui_test(
            "Heap stress 2000 ops",
            kernel_test_results.heap_stress
        );
        kernel_test_ui_test(
            "Heap out of memory",
            kernel_test_results.heap_out_of_memory
        );

        kernel_test_ui_test(
            "Timer IRQ0",
            kernel_test_results.timer_irq
        );

        kernel_test_ui_test(
            "Paging enabled",
            kernel_test_results.paging_enabled
        );

        kernel_test_ui_test(
            "Kernel in higher half",
            kernel_test_results.paging_higher_half
        );

        kernel_test_ui_test(
            "Paging direct map",
            kernel_test_results.paging_direct_map
        );

        kernel_test_ui_test(
            "Lower 3 GiB unmapped",
            kernel_test_results.paging_null_page
        );

        kernel_test_ui_test(
            "Page map and unmap",
            kernel_test_results.paging_map_unmap
        );

        kernel_test_ui_status("Arrow keys: more pages");
    }
    else if (page == 2)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Scheduler, Process and User Tests");

        kernel_test_ui_test(
            "Timer uptime",
            kernel_test_results.timer_uptime
        );

        kernel_test_ui_test(
            "Sleep 100 ms",
            kernel_test_results.timer_sleep
        );

        kernel_test_ui_test(
            "Thread create and join",
            kernel_test_results.thread_create_join
        );

        kernel_test_ui_test(
            "Preemption",
            kernel_test_results.thread_preemption
        );

        kernel_test_ui_test(
            "Sleep wake order",
            kernel_test_results.thread_sleep_order
        );

        kernel_test_ui_test(
            "32 threads",
            kernel_test_results.thread_many
        );

        kernel_test_ui_test(
            "Process create and exit",
            kernel_test_results.process_create_exit
        );

        kernel_test_ui_test(
            "Separate address spaces",
            kernel_test_results.process_address_spaces
        );

        kernel_test_ui_test(
            "Process threads",
            kernel_test_results.process_threads
        );

        kernel_test_ui_test(
            "Exit ends all threads",
            kernel_test_results.process_exit_kills_threads
        );

        kernel_test_ui_test(
            "Process memory freed",
            kernel_test_results.process_memory_freed
        );

        kernel_test_ui_test(
            "Ring 3 entry",
            kernel_test_results.user_entry
        );

        kernel_test_ui_test(
            "User faults contained",
            kernel_test_results.user_faults
        );

        kernel_test_ui_test(
            "Ring 3 preemption",
            kernel_test_results.user_preemption
        );

        kernel_test_ui_test(
            "User memory freed",
            kernel_test_results.user_memory_freed
        );

        kernel_test_ui_test(
            "System call basics",
            kernel_test_results.syscall_basics
        );

        kernel_test_ui_test(
            "System call write",
            kernel_test_results.syscall_write
        );

        kernel_test_ui_test(
            "System call exit",
            kernel_test_results.syscall_exit
        );

        kernel_test_ui_test(
            "Other int vectors fault",
            kernel_test_results.syscall_bad_gate
        );

        kernel_test_ui_test(
            "Two programs take turns",
            kernel_test_results.syscall_two_programs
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
    else if (page == 3)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Program Output");

        console_draw(KERNEL_TEST_MARGIN_X, KERNEL_TEST_TEST_START_Y,
                     KERNEL_TEST_LABEL_COLOR);

        kernel_test_ui_status("Also sent to the serial port");
    }
    else if (page == 4 || page == 5)
    {
        uint16_t start_index =
            page == 4 ? 0 : 16;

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

static void kernel_test_log(
    const char* name,
    int passed,
    uint32_t* passed_count,
    uint32_t* failed_count
)
{
    kprintf("TEST %-26s %s\n", name, passed ? "PASS" : "FAIL");

    if (passed)
    {
        ++*passed_count;
    }
    else
    {
        ++*failed_count;
    }
}

/*
 * Machine-readable results on the serial port, so a script (or CI)
 * can check a boot without looking at the screen.
 */
static void kernel_test_log_results(void)
{
    uint32_t passed = 0;
    uint32_t failed = 0;
    const kernel_test_results_t* r = &kernel_test_results;

    kprintf("\nKernel diagnostics:\n");

    kernel_test_log("page_allocation", r->page_allocation, &passed, &failed);
    kernel_test_log("reserved_memory", r->reserved_memory, &passed, &failed);
    kernel_test_log("multiple_page_allocation", r->multiple_page_allocation, &passed, &failed);
    kernel_test_log("multiple_page_reuse", r->multiple_page_reuse, &passed, &failed);
    kernel_test_log("invalid_page_free", r->invalid_page_free, &passed, &failed);
    kernel_test_log("page_fragmentation", r->page_fragmentation, &passed, &failed);
    kernel_test_log("pmm_stress", r->pmm_stress, &passed, &failed);
    kernel_test_log("heap_allocation", r->heap_allocation, &passed, &failed);
    kernel_test_log("heap_multiple_allocation", r->heap_multiple_allocation, &passed, &failed);
    kernel_test_log("heap_allocation_sizes", r->heap_allocation_sizes, &passed, &failed);
    kernel_test_log("heap_free_reuse", r->heap_free_reuse, &passed, &failed);
    kernel_test_log("heap_coalescing", r->heap_coalescing, &passed, &failed);
    kernel_test_log("heap_realloc", r->heap_realloc, &passed, &failed);
    kernel_test_log("heap_stress", r->heap_stress, &passed, &failed);
    kernel_test_log("heap_out_of_memory", r->heap_out_of_memory, &passed, &failed);
    kernel_test_log("timer_irq", r->timer_irq, &passed, &failed);
    kernel_test_log("paging_enabled", r->paging_enabled, &passed, &failed);
    kernel_test_log("paging_higher_half", r->paging_higher_half, &passed, &failed);
    kernel_test_log("paging_direct_map", r->paging_direct_map, &passed, &failed);
    kernel_test_log("paging_lower_half_unmapped", r->paging_null_page, &passed, &failed);
    kernel_test_log("paging_map_unmap", r->paging_map_unmap, &passed, &failed);
    kernel_test_log("timer_uptime", r->timer_uptime, &passed, &failed);
    kernel_test_log("timer_sleep", r->timer_sleep, &passed, &failed);
    kernel_test_log("thread_create_join", r->thread_create_join, &passed, &failed);
    kernel_test_log("thread_preemption", r->thread_preemption, &passed, &failed);
    kernel_test_log("thread_sleep_order", r->thread_sleep_order, &passed, &failed);
    kernel_test_log("thread_many", r->thread_many, &passed, &failed);
    kernel_test_log("process_create_exit", r->process_create_exit, &passed, &failed);
    kernel_test_log("process_address_spaces", r->process_address_spaces, &passed, &failed);
    kernel_test_log("process_threads", r->process_threads, &passed, &failed);
    kernel_test_log("process_exit_kills_threads", r->process_exit_kills_threads, &passed, &failed);
    kernel_test_log("process_memory_freed", r->process_memory_freed, &passed, &failed);
    kernel_test_log("user_mode_entry", r->user_entry, &passed, &failed);
    kernel_test_log("user_mode_faults", r->user_faults, &passed, &failed);
    kernel_test_log("user_mode_preemption", r->user_preemption, &passed, &failed);
    kernel_test_log("user_mode_memory_freed", r->user_memory_freed, &passed, &failed);
    kernel_test_log("syscall_basics", r->syscall_basics, &passed, &failed);
    kernel_test_log("syscall_write", r->syscall_write, &passed, &failed);
    kernel_test_log("syscall_exit", r->syscall_exit, &passed, &failed);
    kernel_test_log("syscall_bad_gate", r->syscall_bad_gate, &passed, &failed);
    kernel_test_log("syscall_two_programs", r->syscall_two_programs, &passed, &failed);

    kprintf("TESTS DONE: %u passed, %u failed\n",
        (unsigned)passed, (unsigned)failed);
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

    kernel_test_results.heap_free_reuse =
        test_heap_free_reuse();
    kernel_test_results.heap_coalescing =
        test_heap_coalescing();
    kernel_test_results.heap_realloc =
        test_heap_realloc();
    kernel_test_results.heap_stress =
        test_heap_stress();
    kernel_test_results.heap_out_of_memory =
        test_heap_out_of_memory();

    kernel_test_results.timer_irq =
        kernel_test_timer_irq();

    kernel_test_results.paging_enabled =
        test_paging_enabled();

    kernel_test_results.paging_higher_half =
        test_paging_higher_half();

    kernel_test_results.paging_direct_map =
        test_paging_direct_map();

    kernel_test_results.paging_null_page =
        test_paging_lower_half_unmapped();

    kernel_test_results.paging_map_unmap =
        test_paging_map_unmap();

    kernel_test_results.timer_uptime = test_timer_uptime();
    kernel_test_results.timer_sleep = test_timer_sleep();
    kernel_test_results.thread_create_join = test_thread_create_join();
    kernel_test_results.thread_preemption = test_thread_preemption();
    kernel_test_results.thread_sleep_order = test_thread_sleep_order();
    kernel_test_results.thread_many = test_thread_many();
    kernel_test_results.process_create_exit =
        test_process_create_exit();
    kernel_test_results.process_address_spaces =
        test_process_address_spaces();
    kernel_test_results.process_threads =
        test_process_threads();
    kernel_test_results.process_exit_kills_threads =
        test_process_exit_kills_threads();
    kernel_test_results.process_memory_freed =
        test_process_memory_freed();
    kernel_test_results.user_entry =
        test_user_mode_entry();
    kernel_test_results.user_faults =
        test_user_mode_faults();
    kernel_test_results.user_preemption =
        test_user_mode_preemption();
    kernel_test_results.user_memory_freed =
        test_user_mode_memory_freed();
    kernel_test_results.syscall_basics =
        test_syscall_basics();
    kernel_test_results.syscall_write =
        test_syscall_write();
    kernel_test_results.syscall_exit =
        test_syscall_exit();
    kernel_test_results.syscall_bad_gate =
        test_syscall_bad_gate();
    kernel_test_results.syscall_two_programs =
        test_syscall_two_programs();

    kernel_test_log_results();

    uint16_t current_page = 1;

    kernel_test_render_page(current_page);

    while (1)
    {
        if (!keyboard_has_data())
        {
            /* Sleep until the next interrupt instead of spinning. */
            __asm__ volatile ("hlt");
            continue;
        }

        {
            unsigned char scancode =
                keyboard_read_scancode();

            keyboard_update_state(scancode);

            if (keyboard_is_arrow_down(scancode) &&
                !keyboard_is_release(scancode))
            {
                if (current_page < KERNEL_TEST_PAGE_COUNT)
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
