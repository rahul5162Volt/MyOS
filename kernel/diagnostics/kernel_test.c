#include "kernel_test.h"

#include "kernel_test_results.h"

#include "tests/kernel_test_memory.h"
#include "tests/kernel_test_pmm_basic.h"
#include "tests/kernel_test_pmm_advanced.h"
#include "tests/kernel_test_heap.h"
#include "tests/kernel_test_arch.h"
#include "arch_test.h"
#include "tests/kernel_test_interrupts.h"
#include "tests/kernel_test_paging.h"
#include "tests/kernel_test_pci.h"
#include "tests/kernel_test_usb.h"
#include "tests/kernel_test_scheduler.h"
#include "tests/kernel_test_shell.h"
#include "tests/kernel_test_menu.h"
#include "tests/kernel_test_display.h"
#include "tests/kernel_test_sync.h"
#include "tests/kernel_test_console.h"
#include "tests/kernel_test_input.h"
#include "tests/kernel_test_process.h"
#include "tests/kernel_test_program.h"
#include "tests/kernel_test_user.h"
#include "tests/kernel_test_apps.h"
#include "tests/kernel_test_clock.h"
#include "tests/kernel_test_disk.h"
#include "tests/kernel_test_boot.h"
#include "tests/kernel_test_editor.h"
#include "tests/kernel_test_fat.h"
#include "tests/kernel_test_fat_write.h"
#include "tests/kernel_test_vfs.h"
#include "console/console.h"
#include "cpu/fpu.h"
#include "ui/kernel_test_ui.h"
#include "ui/kernel_test_ui_config.h"

#include "../interrupts/irq.h"

#include "keyboard.h"
#include "kprintf.h"
#include "mouse.h"
#include "time/timer.h"
#include "pci.h"
#include "boot_disk.h"
#include "screen_kit.h"

static kernel_test_results_t kernel_test_results;

/* One row for two tests that run or don't run together. */
static int kernel_test_both(int first, int second)
{
    return first == KERNEL_TEST_NOT_RUN ? KERNEL_TEST_NOT_RUN : first && second;
}

static void kernel_test_render_page(uint16_t page)
{
    kernel_test_ui_render_page(page);

    if (page == 1)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Memory Tests");

        kernel_test_ui_test("Page allocation", kernel_test_results.page_allocation);

        kernel_test_ui_test("Reserved memory", kernel_test_results.reserved_memory);

        kernel_test_ui_test("Multiple allocation", kernel_test_results.multiple_page_allocation);

        kernel_test_ui_test("Multiple page reuse", kernel_test_results.multiple_page_reuse);

        kernel_test_ui_test("Invalid page free", kernel_test_results.invalid_page_free);

        kernel_test_ui_test("Page fragmentation", kernel_test_results.page_fragmentation);

        kernel_test_ui_test("PMM stress", kernel_test_results.pmm_stress);

        kernel_test_ui_test("Heap allocation", kernel_test_results.heap_allocation);

        kernel_test_ui_test("Heap multiple allocation",
                            kernel_test_results.heap_multiple_allocation);

        kernel_test_ui_test("Heap allocation sizes", kernel_test_results.heap_allocation_sizes);

        kernel_test_ui_test("Heap free and reuse", kernel_test_results.heap_free_reuse);
        kernel_test_ui_test("Heap coalescing", kernel_test_results.heap_coalescing);
        kernel_test_ui_test("Heap realloc and calloc", kernel_test_results.heap_realloc);
        kernel_test_ui_test("Heap stress 2000 ops", kernel_test_results.heap_stress);
        kernel_test_ui_test("Heap out of memory", kernel_test_results.heap_out_of_memory);

        kernel_test_ui_test("Timer IRQ0", kernel_test_results.timer_irq);

        kernel_test_ui_test("Paging enabled", kernel_test_results.paging_enabled);

        kernel_test_ui_test("Kernel in higher half", kernel_test_results.paging_higher_half);

        kernel_test_ui_test("Paging direct map", kernel_test_results.paging_direct_map);

        kernel_test_ui_test("Lower 3 GiB unmapped", kernel_test_results.paging_null_page);

        kernel_test_ui_test("Page map and unmap", kernel_test_results.paging_map_unmap);

        kernel_test_ui_test("Diagnostics page numbers", kernel_test_results.diagnostics_pages);

        kernel_test_ui_test("One program holds screen", kernel_test_results.screen_one_holder);

        kernel_test_ui_test("Shared pages not freed", kernel_test_results.paging_shared_page);

        kernel_test_ui_test("Program maps the screen", kernel_test_results.display_program);

        kernel_test_ui_test("Screen is not call memory",
                            kernel_test_results.display_memory_refused);

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 2)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Scheduler, User and Clock Tests");

        kernel_test_ui_test("Timer uptime", kernel_test_results.timer_uptime);

        kernel_test_ui_test("Sleep 100 ms", kernel_test_results.timer_sleep);

        kernel_test_ui_test("Thread create and join", kernel_test_results.thread_create_join);

        kernel_test_ui_test("Preemption", kernel_test_results.thread_preemption);

        kernel_test_ui_test("Sleep wake order", kernel_test_results.thread_sleep_order);

        kernel_test_ui_test("Processor layer", kernel_test_results.arch_frames &&
                                                   kernel_test_results.arch_context &&
                                                   kernel_test_results.arch_interrupts &&
                                                   kernel_test_results.thread_float_state);

        kernel_test_ui_test("32 threads", kernel_test_results.thread_many);

        kernel_test_ui_test("Process create and exit", kernel_test_results.process_create_exit);

        kernel_test_ui_test("Separate address spaces", kernel_test_results.process_address_spaces);

        kernel_test_ui_test("Process threads", kernel_test_results.process_threads);

        kernel_test_ui_test("Exit ends all threads",
                            kernel_test_results.process_exit_kills_threads);

        kernel_test_ui_test("Process memory freed", kernel_test_results.process_memory_freed);

        kernel_test_ui_test("Ring 3 entry", kernel_test_results.user_entry);

        kernel_test_ui_test("User faults contained", kernel_test_results.user_faults);

        kernel_test_ui_test("Ring 3 preemption", kernel_test_results.user_preemption);

        kernel_test_ui_test("User memory freed", kernel_test_results.user_memory_freed);

        kernel_test_ui_test("System call basics", kernel_test_results.syscall_basics);

        kernel_test_ui_test("System call write", kernel_test_results.syscall_write);

        kernel_test_ui_test("System call exit", kernel_test_results.syscall_exit);

        kernel_test_ui_test("Other int vectors fault", kernel_test_results.syscall_bad_gate);

        kernel_test_ui_test("Two programs take turns", kernel_test_results.syscall_two_programs);

        kernel_test_ui_test("Clock register decoding", kernel_test_results.clock_decode);

        kernel_test_ui_test("Clock moves forward", kernel_test_results.clock_ticks);

        kernel_test_ui_test("System call time", kernel_test_results.clock_time_call);

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 3)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Isolation, App, Lock and Input Tests");

        kernel_test_ui_test("Bad syscall pointer ends it",
                            kernel_test_results.isolation_bad_pointers);

        kernel_test_ui_test("Kernel memory protected", kernel_test_results.isolation_kernel_memory);

        kernel_test_ui_test("Process memory private", kernel_test_results.isolation_other_process);

        kernel_test_ui_test("Other programs keep running", kernel_test_results.isolation_neighbor);

        kernel_test_ui_test("Font: printable ASCII", kernel_test_results.font_printable_ascii);

        kernel_test_ui_test("Font: smooth blending", kernel_test_results.font_blending);

        kernel_test_ui_test("Calculator arithmetic", kernel_test_results.calculator_eval);

        kernel_test_ui_test("Editor lines and undo", kernel_test_results.editor_lines);

        kernel_test_ui_test("Editor selection and paste", kernel_test_results.editor_selection);

        kernel_test_ui_test("Editor saves files", kernel_test_results.editor_files);

        kernel_test_ui_test("Menu program", kernel_test_results.menu_program);

        kernel_test_ui_test("Wait queue wake order", kernel_test_results.sync_wait_queue);

        kernel_test_ui_test("Mutex keeps one owner", kernel_test_results.sync_mutex_exclusion);

        kernel_test_ui_test("Mutex waiters block", kernel_test_results.sync_mutex_blocking);

        kernel_test_ui_test("Semaphore bounded buffer", kernel_test_results.sync_semaphore);

        kernel_test_ui_test("Killed threads free locks", kernel_test_results.sync_killed_threads);

        kernel_test_ui_test("Key events and modifiers", kernel_test_results.input_key_events);

        kernel_test_ui_test("Key read sleeps", kernel_test_results.input_blocking_read);

        kernel_test_ui_test("Killed key reader", kernel_test_results.input_killed_reader);

        kernel_test_ui_test("Program reads keys", kernel_test_results.input_read_key_call);

        kernel_test_ui_test("Console lines stay whole", kernel_test_results.console_lines_apart);

        kernel_test_ui_test("Kernel log ends lines", kernel_test_results.console_log_apart);

        kernel_test_ui_test("Threads share console", kernel_test_results.console_threads);

        if (irq_get_count(1) > 0)
        {
            kernel_test_ui_test("Keyboard IRQ1", 1);
        }

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 4)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Disk and File System Tests");

        kernel_test_ui_test("Disk cache, retries and time limits",
                            kernel_test_results.disk_block_bounds &&
                                kernel_test_results.disk_cache && kernel_test_results.disk_retry &&
                                kernel_test_results.disk_wait_time);

        kernel_test_ui_test("Boot disk read", kernel_test_results.disk_read);

        kernel_test_ui_test("Boot disk programs", kernel_test_results.boot_programs);

        kernel_test_ui_test("Disk write and read back", kernel_test_results.disk_write);

        kernel_test_ui_test("Two threads share a disk", kernel_test_results.disk_threads);

        kernel_test_ui_test("FAT volume found", kernel_test_results.fat_mount);

        kernel_test_ui_test("FAT paths and long names", kernel_test_results.fat_names);

        kernel_test_ui_test("FAT directory listing", kernel_test_results.fat_directories);

        kernel_test_ui_test("FAT file across clusters", kernel_test_results.fat_large_file);

        kernel_test_ui_test("FAT damaged volume", kernel_test_results.fat_damaged);

        kernel_test_ui_test("VFS open, read and close", kernel_test_results.vfs_open_read);

        kernel_test_ui_test("VFS stat and listing", kernel_test_results.vfs_directories);

        kernel_test_ui_test("VFS refuses bad requests", kernel_test_results.vfs_errors);

        kernel_test_ui_test("Program reads files", kernel_test_results.syscall_files);

        kernel_test_ui_test("Bad file call pointers", kernel_test_results.syscall_file_pointers);

        kernel_test_ui_test("FAT create, write, delete", kernel_test_results.fat_write);

        kernel_test_ui_test("FAT full volume", kernel_test_results.fat_full);

        kernel_test_ui_test("VFS write, folders, rename",
                            kernel_test_results.vfs_write && kernel_test_results.fat_folders);

        kernel_test_ui_test("Program writes files", kernel_test_results.syscall_file_write);

        kernel_test_ui_test("Program loaded and run", kernel_test_results.program_run);

        kernel_test_ui_test("Program memory rights", kernel_test_results.program_memory);

        kernel_test_ui_test("Bad programs refused", kernel_test_results.program_refused);

        kernel_test_ui_test("C library in a program", kernel_test_results.program_library);

        kernel_test_ui_test("Shell built-in commands", kernel_test_results.shell_commands);

        kernel_test_ui_test("Shell programs, mkdir, mv",
                            kernel_test_both(kernel_test_results.shell_programs,
                                             kernel_test_results.shell_folders));

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 5)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Program Output");

        console_draw(KERNEL_TEST_MARGIN_X, KERNEL_TEST_TEST_START_Y, KERNEL_TEST_LABEL_COLOR);

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == KERNEL_TEST_E820_PAGE || page == KERNEL_TEST_E820_PAGE + 1)
    {
        uint16_t start_index = page == KERNEL_TEST_E820_PAGE ? 0 : KERNEL_TEST_E820_ROWS;

        uint16_t end_index = start_index + KERNEL_TEST_E820_ROWS;

        uint16_t region_count = kernel_test_get_memory_map_count();

        if (end_index > region_count)
        {
            end_index = region_count;
        }

        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("E820 Memory Map");

        kernel_test_ui_count("Memory Regions", region_count);

        for (uint16_t i = start_index; i < end_index; ++i)
        {
            memory_region_t region;

            kernel_test_get_memory_region(i, &region);

            kernel_test_ui_memory_region(i, i - start_index, &region);
        }

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 8)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("PCI Devices");

        kernel_test_ui_test("Bus scan", kernel_test_results.pci_scan);

        kernel_test_ui_test("Host bridge found", kernel_test_results.pci_host_bridge);

        kernel_test_ui_pci_devices();

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 9)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Input Devices");

        kernel_test_ui_test("Mouse packet decoding", kernel_test_results.input_mouse_packets);

        kernel_test_ui_test("Mouse events and bounds", kernel_test_results.input_mouse_events);

        kernel_test_ui_test("USB key reports", kernel_test_results.usb_keyboard);

        kernel_test_ui_test("USB key repeat", kernel_test_results.usb_key_repeat);

        kernel_test_ui_test("USB mouse reports", kernel_test_results.usb_mouse);

        kernel_test_ui_test("USB descriptors", kernel_test_results.usb_descriptors);

        kernel_test_ui_test("USB controller", kernel_test_results.usb_controller);

        kernel_test_ui_input_devices();

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 10)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section(irq_uses_apic() ? "Interrupts: APIC" : "Interrupts: PIC and PIT");

        kernel_test_ui_test("ACPI interrupt table", kernel_test_results.acpi_madt);

        kernel_test_ui_test("Interrupt routing", kernel_test_results.interrupt_routing);

        kernel_test_ui_test("Clock rate", kernel_test_results.timer_rate);

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 11)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section(fpu_has_sse() ? "Floating Point: x87 and SSE"
                                             : "Floating Point: x87");

        kernel_test_ui_test("Programs keep registers", kernel_test_results.float_registers);

        kernel_test_ui_test("Float error ends program", kernel_test_results.float_fault);

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 12)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section(boot_disk_find() == boot_disk_memory()
                                   ? "Boot Disk: copy in RAM, saves are not kept"
                                   : "Boot Disk: read and written directly");

        kernel_test_ui_test("Boot volume copied to RAM", kernel_test_results.boot_memory);

        kernel_test_ui_test("Boot disk recognized", kernel_test_results.boot_disk_choice);

        kernel_test_ui_test("Loader information", kernel_test_results.boot_info);

        kernel_test_ui_test("Kernel file for UEFI", kernel_test_results.boot_kernel_file);

        kernel_test_ui_test("AHCI command layout", kernel_test_results.disk_ahci_command);

        kernel_test_ui_test("SATA error recovery", kernel_test_results.disk_ahci_recovery);

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
    else if (page == 13)
    {
        kernel_test_ui_title("Kernel Diagnostics");

        kernel_test_ui_section("Desktop");

        kernel_test_ui_test("Windows move and focus", kernel_test_results.display_windows);

        kernel_test_ui_test("Bad mouse pointer refused", kernel_test_results.display_mouse_refused);

        kernel_test_ui_test("Programs run in windows", kernel_test_results.display_apps);

        kernel_test_ui_status("Up/Down: pages   Esc: back");
    }
}

static void kernel_test_log(const char* name, int passed, uint32_t* passed_count,
                            uint32_t* failed_count)
{
    if (passed == KERNEL_TEST_NOT_RUN)
    {
        kprintf("TEST %-26s NOT RUN (needs programs)\n", name);
        return;
    }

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
static uint32_t kernel_test_log_results(void)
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
    kernel_test_log("arch_frames", r->arch_frames, &passed, &failed);
    kernel_test_log("arch_context", r->arch_context, &passed, &failed);
    kernel_test_log("arch_interrupts", r->arch_interrupts, &passed, &failed);
    kernel_test_log("thread_float_state", r->thread_float_state, &passed, &failed);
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

    kernel_test_log("isolation_bad_pointers", r->isolation_bad_pointers, &passed, &failed);
    kernel_test_log("isolation_kernel_memory", r->isolation_kernel_memory, &passed, &failed);
    kernel_test_log("isolation_other_process", r->isolation_other_process, &passed, &failed);
    kernel_test_log("isolation_neighbor", r->isolation_neighbor, &passed, &failed);

    kernel_test_log("font_printable_ascii", r->font_printable_ascii, &passed, &failed);
    kernel_test_log("font_blending", r->font_blending, &passed, &failed);
    kernel_test_log("calculator_eval", r->calculator_eval, &passed, &failed);
    kernel_test_log("editor_lines", r->editor_lines, &passed, &failed);
    kernel_test_log("editor_selection", r->editor_selection, &passed, &failed);
    kernel_test_log("editor_files", r->editor_files, &passed, &failed);
    kernel_test_log("menu_program", r->menu_program, &passed, &failed);
    kernel_test_log("boot_programs", r->boot_programs, &passed, &failed);
    kernel_test_log("screen_one_holder", r->screen_one_holder, &passed, &failed);
    kernel_test_log("paging_shared_page", r->paging_shared_page, &passed, &failed);
    kernel_test_log("display_program", r->display_program, &passed, &failed);
    kernel_test_log("display_memory_refused", r->display_memory_refused, &passed, &failed);
    kernel_test_log("display_windows", r->display_windows, &passed, &failed);
    kernel_test_log("display_mouse_refused", r->display_mouse_refused, &passed, &failed);
    kernel_test_log("display_apps", r->display_apps, &passed, &failed);

    kernel_test_log("sync_wait_queue", r->sync_wait_queue, &passed, &failed);
    kernel_test_log("sync_mutex_exclusion", r->sync_mutex_exclusion, &passed, &failed);
    kernel_test_log("sync_mutex_blocking", r->sync_mutex_blocking, &passed, &failed);
    kernel_test_log("sync_semaphore", r->sync_semaphore, &passed, &failed);
    kernel_test_log("sync_killed_threads", r->sync_killed_threads, &passed, &failed);

    kernel_test_log("input_key_events", r->input_key_events, &passed, &failed);
    kernel_test_log("input_blocking_read", r->input_blocking_read, &passed, &failed);
    kernel_test_log("input_killed_reader", r->input_killed_reader, &passed, &failed);
    kernel_test_log("input_read_key_call", r->input_read_key_call, &passed, &failed);
    kernel_test_log("input_mouse_packets", r->input_mouse_packets, &passed, &failed);
    kernel_test_log("input_mouse_events", r->input_mouse_events, &passed, &failed);
    kernel_test_log("console_lines_apart", r->console_lines_apart, &passed, &failed);
    kernel_test_log("console_log_apart", r->console_log_apart, &passed, &failed);
    kernel_test_log("console_threads", r->console_threads, &passed, &failed);

    kernel_test_log("clock_decode", r->clock_decode, &passed, &failed);
    kernel_test_log("clock_ticks", r->clock_ticks, &passed, &failed);
    kernel_test_log("clock_time_call", r->clock_time_call, &passed, &failed);

    kernel_test_log("disk_block_bounds", r->disk_block_bounds, &passed, &failed);
    kernel_test_log("disk_cache", r->disk_cache, &passed, &failed);
    kernel_test_log("disk_retry", r->disk_retry, &passed, &failed);
    kernel_test_log("disk_wait_time", r->disk_wait_time, &passed, &failed);
    kernel_test_log("disk_read", r->disk_read, &passed, &failed);
    kernel_test_log("disk_write", r->disk_write, &passed, &failed);
    kernel_test_log("disk_threads", r->disk_threads, &passed, &failed);
    kernel_test_log("fat_mount", r->fat_mount, &passed, &failed);
    kernel_test_log("fat_names", r->fat_names, &passed, &failed);
    kernel_test_log("fat_directories", r->fat_directories, &passed, &failed);
    kernel_test_log("fat_large_file", r->fat_large_file, &passed, &failed);
    kernel_test_log("fat_damaged", r->fat_damaged, &passed, &failed);
    kernel_test_log("vfs_open_read", r->vfs_open_read, &passed, &failed);
    kernel_test_log("vfs_directories", r->vfs_directories, &passed, &failed);
    kernel_test_log("vfs_errors", r->vfs_errors, &passed, &failed);
    kernel_test_log("program_run", r->program_run, &passed, &failed);
    kernel_test_log("program_memory", r->program_memory, &passed, &failed);
    kernel_test_log("program_refused", r->program_refused, &passed, &failed);
    kernel_test_log("program_library", r->program_library, &passed, &failed);
    kernel_test_log("syscall_files", r->syscall_files, &passed, &failed);
    kernel_test_log("syscall_file_pointers", r->syscall_file_pointers, &passed, &failed);

    kernel_test_log("fat_write", r->fat_write, &passed, &failed);
    kernel_test_log("fat_full", r->fat_full, &passed, &failed);
    kernel_test_log("vfs_write", r->vfs_write, &passed, &failed);
    kernel_test_log("fat_folders", r->fat_folders, &passed, &failed);
    kernel_test_log("syscall_file_write", r->syscall_file_write, &passed, &failed);

    kernel_test_log("shell_commands", r->shell_commands, &passed, &failed);
    kernel_test_log("shell_programs", r->shell_programs, &passed, &failed);
    kernel_test_log("shell_folders", r->shell_folders, &passed, &failed);

    kernel_test_log("usb_keyboard", r->usb_keyboard, &passed, &failed);
    kernel_test_log("usb_key_repeat", r->usb_key_repeat, &passed, &failed);
    kernel_test_log("usb_mouse", r->usb_mouse, &passed, &failed);
    kernel_test_log("usb_descriptors", r->usb_descriptors, &passed, &failed);
    kernel_test_log("usb_controller", r->usb_controller, &passed, &failed);
    kernel_test_log("pci_scan", r->pci_scan, &passed, &failed);
    kernel_test_log("pci_host_bridge", r->pci_host_bridge, &passed, &failed);

    kernel_test_log("acpi_madt", r->acpi_madt, &passed, &failed);
    kernel_test_log("interrupt_routing", r->interrupt_routing, &passed, &failed);
    kernel_test_log("timer_rate", r->timer_rate, &passed, &failed);
    kernel_test_log("diagnostics_pages", r->diagnostics_pages, &passed, &failed);
    kernel_test_log("boot_memory", r->boot_memory, &passed, &failed);
    kernel_test_log("boot_disk_choice", r->boot_disk_choice, &passed, &failed);
    kernel_test_log("boot_info", r->boot_info, &passed, &failed);
    kernel_test_log("boot_kernel_file", r->boot_kernel_file, &passed, &failed);
    kernel_test_log("disk_ahci_command", r->disk_ahci_command, &passed, &failed);
    kernel_test_log("disk_ahci_recovery", r->disk_ahci_recovery, &passed, &failed);

    kernel_test_log("float_registers", r->float_registers, &passed, &failed);
    kernel_test_log("float_fault", r->float_fault, &passed, &failed);

    kprintf("TESTS DONE: %u passed, %u failed\n", (unsigned)passed, (unsigned)failed);

    return failed;
}

uint32_t kernel_test_run(kernel_test_progress_t progress)
{
    const uint32_t total = sizeof(kernel_test_results_t) / sizeof(int);
    uint32_t done = 0;

#define KERNEL_TEST_RUN(result, test)        \
    do                                       \
    {                                        \
        kernel_test_results.result = test(); \
        progress(++done, total);             \
    } while (0)

/* A test that runs a program: a kernel without programs leaves it out. */
#ifdef MYOS_NO_USER_PROGRAMS
#define KERNEL_TEST_RUN_PROGRAM(result, test)             \
    do                                                    \
    {                                                     \
        kernel_test_results.result = KERNEL_TEST_NOT_RUN; \
        progress(++done, total);                          \
    } while (0)
#else
#define KERNEL_TEST_RUN_PROGRAM(result, test) KERNEL_TEST_RUN(result, test)
#endif

    KERNEL_TEST_RUN(page_allocation, test_page_allocation);
    KERNEL_TEST_RUN(reserved_memory, test_reserved_memory);
    KERNEL_TEST_RUN(multiple_page_allocation, test_multiple_page_allocation);
    KERNEL_TEST_RUN(multiple_page_reuse, test_multiple_page_reuse);
    KERNEL_TEST_RUN(invalid_page_free, test_invalid_page_free);
    KERNEL_TEST_RUN(page_fragmentation, test_page_fragmentation);
    KERNEL_TEST_RUN(pmm_stress, test_pmm_stress);
    KERNEL_TEST_RUN(heap_allocation, test_heap_allocation);
    KERNEL_TEST_RUN(heap_multiple_allocation, test_heap_multiple_allocation);
    KERNEL_TEST_RUN(heap_allocation_sizes, test_heap_allocation_sizes);
    KERNEL_TEST_RUN(heap_free_reuse, test_heap_free_reuse);
    KERNEL_TEST_RUN(heap_coalescing, test_heap_coalescing);
    KERNEL_TEST_RUN(heap_realloc, test_heap_realloc);
    KERNEL_TEST_RUN(heap_stress, test_heap_stress);
    KERNEL_TEST_RUN(heap_out_of_memory, test_heap_out_of_memory);
    KERNEL_TEST_RUN(timer_irq, kernel_test_timer_irq);
    KERNEL_TEST_RUN(arch_frames, test_arch_frames);
    KERNEL_TEST_RUN(arch_context, test_arch_context);
    KERNEL_TEST_RUN(arch_interrupts, arch_test_interrupt_registers);
    KERNEL_TEST_RUN(thread_float_state, test_thread_float_state);
    KERNEL_TEST_RUN(paging_enabled, test_paging_enabled);
    KERNEL_TEST_RUN(paging_higher_half, test_paging_higher_half);
    KERNEL_TEST_RUN(paging_direct_map, test_paging_direct_map);
    KERNEL_TEST_RUN(paging_null_page, test_paging_lower_half_unmapped);
    KERNEL_TEST_RUN(paging_map_unmap, test_paging_map_unmap);
    KERNEL_TEST_RUN(timer_uptime, test_timer_uptime);
    KERNEL_TEST_RUN(timer_sleep, test_timer_sleep);
    KERNEL_TEST_RUN(thread_create_join, test_thread_create_join);
    KERNEL_TEST_RUN(thread_preemption, test_thread_preemption);
    KERNEL_TEST_RUN(thread_sleep_order, test_thread_sleep_order);
    KERNEL_TEST_RUN(thread_many, test_thread_many);
    KERNEL_TEST_RUN(process_create_exit, test_process_create_exit);
    KERNEL_TEST_RUN(process_address_spaces, test_process_address_spaces);
    KERNEL_TEST_RUN(process_threads, test_process_threads);
    KERNEL_TEST_RUN(process_exit_kills_threads, test_process_exit_kills_threads);
    KERNEL_TEST_RUN(process_memory_freed, test_process_memory_freed);
    KERNEL_TEST_RUN(console_lines_apart, test_console_lines_apart);
    KERNEL_TEST_RUN(console_log_apart, test_console_log_apart);
    KERNEL_TEST_RUN(console_threads, test_console_threads);
    KERNEL_TEST_RUN_PROGRAM(user_entry, test_user_mode_entry);
    KERNEL_TEST_RUN_PROGRAM(user_faults, test_user_mode_faults);
    KERNEL_TEST_RUN_PROGRAM(user_preemption, test_user_mode_preemption);
    KERNEL_TEST_RUN_PROGRAM(user_memory_freed, test_user_mode_memory_freed);
    KERNEL_TEST_RUN_PROGRAM(syscall_basics, test_syscall_basics);
    KERNEL_TEST_RUN_PROGRAM(syscall_write, test_syscall_write);
    KERNEL_TEST_RUN_PROGRAM(syscall_exit, test_syscall_exit);
    KERNEL_TEST_RUN_PROGRAM(syscall_bad_gate, test_syscall_bad_gate);
    KERNEL_TEST_RUN_PROGRAM(syscall_two_programs, test_syscall_two_programs);
    KERNEL_TEST_RUN_PROGRAM(isolation_bad_pointers, test_isolation_bad_pointers);
    KERNEL_TEST_RUN_PROGRAM(isolation_kernel_memory, test_isolation_kernel_memory);
    KERNEL_TEST_RUN_PROGRAM(isolation_other_process, test_isolation_other_process);
    KERNEL_TEST_RUN_PROGRAM(isolation_neighbor, test_isolation_neighbor);
    KERNEL_TEST_RUN(font_printable_ascii, test_font_printable_ascii);
    KERNEL_TEST_RUN(font_blending, test_font_blending);
    KERNEL_TEST_RUN(calculator_eval, test_calculator_eval);
    KERNEL_TEST_RUN_PROGRAM(editor_lines, test_editor_lines);
    KERNEL_TEST_RUN_PROGRAM(editor_selection, test_editor_selection);
    KERNEL_TEST_RUN(sync_wait_queue, test_sync_wait_queue);
    KERNEL_TEST_RUN(sync_mutex_exclusion, test_sync_mutex_exclusion);
    KERNEL_TEST_RUN(sync_mutex_blocking, test_sync_mutex_blocking);
    KERNEL_TEST_RUN(sync_semaphore, test_sync_semaphore);
    KERNEL_TEST_RUN(sync_killed_threads, test_sync_killed);
    KERNEL_TEST_RUN(input_key_events, test_input_key_events);
    KERNEL_TEST_RUN(input_blocking_read, test_input_blocking_read);
    KERNEL_TEST_RUN(input_killed_reader, test_input_killed_reader);
    KERNEL_TEST_RUN_PROGRAM(input_read_key_call, test_syscall_read_key);
    KERNEL_TEST_RUN(input_mouse_packets, test_input_mouse_packets);
    KERNEL_TEST_RUN(input_mouse_events, test_input_mouse_events);
    KERNEL_TEST_RUN(clock_decode, test_clock_decode);
    KERNEL_TEST_RUN(clock_ticks, test_clock_ticks);
    KERNEL_TEST_RUN_PROGRAM(clock_time_call, test_syscall_time);
    KERNEL_TEST_RUN(disk_block_bounds, test_disk_block_bounds);
    KERNEL_TEST_RUN(disk_cache, test_disk_cache);
    KERNEL_TEST_RUN(disk_retry, test_disk_retry);
    KERNEL_TEST_RUN(disk_wait_time, test_disk_wait_time);
    KERNEL_TEST_RUN(disk_read, test_disk_read);
    KERNEL_TEST_RUN(disk_write, test_disk_write);
    KERNEL_TEST_RUN(disk_threads, test_disk_threads);
    KERNEL_TEST_RUN(fat_mount, test_fat_mount);
    KERNEL_TEST_RUN(fat_names, test_fat_names);
    KERNEL_TEST_RUN(fat_directories, test_fat_directories);
    KERNEL_TEST_RUN(fat_large_file, test_fat_large_file);
    KERNEL_TEST_RUN(fat_damaged, test_fat_damaged);
    KERNEL_TEST_RUN(vfs_open_read, test_vfs_open_read);
    KERNEL_TEST_RUN(vfs_directories, test_vfs_directories);
    KERNEL_TEST_RUN(vfs_errors, test_vfs_errors);
    KERNEL_TEST_RUN(fat_write, test_fat_write);
    KERNEL_TEST_RUN(fat_full, test_fat_full);
    KERNEL_TEST_RUN(vfs_write, test_vfs_write);
    KERNEL_TEST_RUN(fat_folders, test_fat_folders);
    KERNEL_TEST_RUN_PROGRAM(syscall_file_write, test_syscall_file_write);
    KERNEL_TEST_RUN_PROGRAM(program_run, test_program_run);
    KERNEL_TEST_RUN_PROGRAM(program_memory, test_program_memory);
    KERNEL_TEST_RUN_PROGRAM(program_refused, test_program_refused);
    KERNEL_TEST_RUN_PROGRAM(program_library, test_program_library);
    KERNEL_TEST_RUN_PROGRAM(syscall_files, test_syscall_files);
    KERNEL_TEST_RUN_PROGRAM(syscall_file_pointers, test_syscall_file_pointers);

    KERNEL_TEST_RUN_PROGRAM(shell_commands, test_shell_commands);
    KERNEL_TEST_RUN_PROGRAM(shell_programs, test_shell_programs);
    KERNEL_TEST_RUN_PROGRAM(shell_folders, test_shell_folders);
    KERNEL_TEST_RUN_PROGRAM(editor_files, test_editor_files);
    KERNEL_TEST_RUN_PROGRAM(menu_program, test_menu_program);
    KERNEL_TEST_RUN_PROGRAM(boot_programs, test_boot_programs);
    KERNEL_TEST_RUN(screen_one_holder, test_screen_one_holder);
    KERNEL_TEST_RUN(paging_shared_page, test_paging_shared_page);
    KERNEL_TEST_RUN_PROGRAM(display_program, test_display_program);
    KERNEL_TEST_RUN_PROGRAM(display_memory_refused, test_display_memory_refused);
    KERNEL_TEST_RUN_PROGRAM(display_windows, test_display_windows);
    KERNEL_TEST_RUN_PROGRAM(display_mouse_refused, test_display_mouse_refused);
    KERNEL_TEST_RUN_PROGRAM(display_apps, test_display_apps);
    KERNEL_TEST_RUN(usb_keyboard, test_usb_keyboard);
    KERNEL_TEST_RUN(usb_key_repeat, test_usb_key_repeat);
    KERNEL_TEST_RUN(usb_mouse, test_usb_mouse);
    KERNEL_TEST_RUN(usb_descriptors, test_usb_descriptors);
    KERNEL_TEST_RUN(usb_controller, test_usb_controller);
    KERNEL_TEST_RUN(pci_scan, test_pci_scan);
    KERNEL_TEST_RUN(pci_host_bridge, test_pci_host_bridge);
    KERNEL_TEST_RUN(acpi_madt, test_acpi_madt);
    KERNEL_TEST_RUN(interrupt_routing, test_interrupt_routing);
    KERNEL_TEST_RUN(timer_rate, test_timer_rate);
    KERNEL_TEST_RUN_PROGRAM(float_registers, test_user_float_registers);
    KERNEL_TEST_RUN_PROGRAM(float_fault, test_user_float_fault);
    KERNEL_TEST_RUN(diagnostics_pages, test_diagnostics_pages);
    KERNEL_TEST_RUN(boot_memory, test_boot_memory);
    KERNEL_TEST_RUN(boot_disk_choice, test_boot_disk_choice);
    KERNEL_TEST_RUN(boot_info, test_boot_info);
    KERNEL_TEST_RUN(boot_kernel_file, test_boot_kernel_file);
    KERNEL_TEST_RUN(disk_ahci_command, test_disk_ahci_command);
    KERNEL_TEST_RUN(disk_ahci_recovery, test_disk_ahci_recovery);

#undef KERNEL_TEST_RUN

    return kernel_test_log_results();
}

/*
 * kit_wait_key() for the input page: draws the mouse as it moves while
 * waiting for a key.
 */
static unsigned char kernel_test_wait_key_with_mouse(void)
{
    mouse_event_t shown = {.x = -1};
    uint16_t width;
    uint16_t height;

    mouse_get_bounds(&width, &height);

    for (;;)
    {
        mouse_event_t mouse;
        key_event_t key;

        mouse_get_state(&mouse);

        if (mouse.x != shown.x || mouse.y != shown.y || mouse.buttons != shown.buttons)
        {
            kernel_test_ui_mouse(&mouse, width, height);
            shown = mouse;
        }

        if (keyboard_read_event_until(&key, timer_ticks() + KERNEL_TEST_MOUSE_POLL_TICKS) &&
            key.code != 0 && !(key.flags & KEY_RELEASED))
        {
            return key.code;
        }
    }
}

/* The next page up or down, or the same one at either end. */
static uint16_t kernel_test_step_page(uint16_t page, int step)
{
    uint16_t regions = kernel_test_get_memory_map_count();
    uint16_t next = page;

    do
    {
        next += step;

        if (next < 1 || next > KERNEL_TEST_PAGE_COUNT)
        {
            return page;
        }
    } while (kernel_test_ui_page_hidden(next, regions));

    return next;
}

void kernel_test_show(void)
{
    uint16_t current_page = 1;

    kernel_test_ui_init();
    kernel_test_render_page(current_page);

    for (;;)
    {
        unsigned char key = current_page == 9 ? kernel_test_wait_key_with_mouse() : kit_wait_key();

        if (key == KIT_KEY_ESCAPE)
        {
            return;
        }

        uint16_t next_page = current_page;

        if (keyboard_is_arrow_down(key))
        {
            next_page = kernel_test_step_page(current_page, 1);
        }
        else if (keyboard_is_arrow_up(key))
        {
            next_page = kernel_test_step_page(current_page, -1);
        }

        if (next_page != current_page)
        {
            current_page = next_page;
            kernel_test_render_page(current_page);
        }
    }
}
