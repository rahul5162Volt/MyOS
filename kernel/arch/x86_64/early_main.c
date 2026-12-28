/*
 * The 64-bit kernel so far: its first log messages, its page tables and
 * a few checks. kernel/kernel.c takes over once interrupts and drivers
 * are 64-bit (#99).
 */

#include "boot_log.h"
#include "cpu.h"
#include "early_tests.h"
#include "kprintf.h"
#include "memory.h"
#include "memory_boot.h"
#include "paging.h"
#include "video_info.h"
#include "vm_layout.h"

void kernel_main(void);

/* kprintf() ends a program's open line first; there are no programs yet. */
void console_end_line(void)
{
}

static __attribute__((noreturn)) void early_stop(const char* reason)
{
    kprintf("KERNEL PANIC: %s\n", reason);
    cpu_stop();
}

void kernel_main(void)
{
    boot_log_start("64-bit ");
    boot_log_memory_map();

    if (!memory_initialize_from_bootloader())
    {
        early_stop("no usable memory for the page bitmaps");
    }

    boot_log_physical_memory();

    if (!paging_initialize(memory_get_usable_end()))
    {
        early_stop("paging: out of memory for page tables");
    }

    kprintf("Four-level paging: kernel at %p, RAM direct-mapped at %p, lower half unmapped\n",
            (void*)KERNEL_VIRTUAL_BASE, (void*)KERNEL_DIRECT_MAP_BASE);

    const video_info_t* video_info = (const video_info_t*)PHYS_TO_VIRT(VIDEO_INFO_PHYSICAL_ADDRESS);

    early_tests_run(video_info->framebuffer, (uint32_t)video_info->pitch * video_info->height);

    kprintf("The 64-bit kernel stops here for now.\n");
    cpu_stop();
}
