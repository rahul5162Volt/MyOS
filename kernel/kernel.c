#include "kernel.h"
#include "kernel_panic.h"
#include "kernel_status.h"
#include "kprintf.h"
#include "serial.h"
#include "cpu/gdt.h"
#include "interrupts/idt.h"
#include "interrupts/irq.h"
#include "interrupts/pic.h"
#include "interrupts/pit.h"
#include "memory.h"
#include "memory_boot.h"
#include "paging.h"
#include "diagnostics/kernel_test.h"

#include "framebuffer.h"
#include "video_info.h"

/* Top of the protected-mode kernel stack (see boot/memory.inc). */
#define KERNEL_STACK_TOP 0x90000

#define BOOT_MEMORY_MAP_ADDRESS       0x0000A000
#define BOOT_MEMORY_MAP_COUNT_ADDRESS 0x0000AFF0

extern unsigned char bss_start;
extern unsigned char kernel_end;

static void kernel_log_memory_map(void)
{
    const memory_region_t* regions =
        (const memory_region_t*)BOOT_MEMORY_MAP_ADDRESS;

    uint16_t count =
        *(const uint16_t*)BOOT_MEMORY_MAP_COUNT_ADDRESS;

    kprintf("E820 memory map (%u entries):\n", count);

    for (uint16_t i = 0; i < count; ++i)
    {
        kprintf("  %016llx - %016llx  type %u\n",
            regions[i].base,
            regions[i].base + regions[i].length - 1,
            (unsigned)regions[i].type);
    }
}

static kernel_status_t kernel_initialize(void)
{
    serial_initialize();

    kprintf("\nMyOS kernel starting\n");
    kprintf("Kernel image 0x00010000 - %p, bss %p - %p\n",
        (void*)&bss_start, (void*)&bss_start, (void*)&kernel_end);

    gdt_initialize(KERNEL_STACK_TOP);
    kprintf("GDT and TSS loaded\n");

    kernel_log_memory_map();

    if (!memory_initialize_from_bootloader())
    {
        kernel_panic("no usable memory for the page bitmaps");
    }

    kprintf("Physical memory: RAM ends at %llx, %u of %u pages free (%u KiB)\n",
        memory_get_usable_end(),
        (unsigned)memory_get_free_pages(),
        (unsigned)memory_get_total_pages(),
        (unsigned)(memory_get_free_pages() * 4));

    const video_info_t* video_info =
        (const video_info_t*)VIDEO_INFO_ADDRESS;

    uint32_t framebuffer_size =
        (uint32_t)video_info->pitch * video_info->height;

    /*
     * Interrupts are still off here, so a fault during setup can only
     * come from the code below. The framebuffer is mapped before the
     * first draw; until then panics only reach the serial port.
     */
    if (!paging_initialize(memory_get_usable_end()))
    {
        kernel_panic("paging: out of memory for page tables");
    }

    if (!paging_identity_map_range(
            video_info->framebuffer,
            framebuffer_size,
            PAGE_WRITABLE))
    {
        kernel_panic("paging: could not map the framebuffer");
    }

    kprintf("Paging enabled: RAM identity-mapped, page 0 unmapped, "
            "%u pages free after page tables\n",
        (unsigned)memory_get_free_pages());

    framebuffer_init(
        video_info->framebuffer,
        video_info->pitch,
        video_info->width,
        video_info->height,
        video_info->bpp
    );

    kprintf("Framebuffer %ux%ux%u at %p, pitch %u\n",
        video_info->width, video_info->height, video_info->bpp,
        (void*)video_info->framebuffer, video_info->pitch);

    idt_initialize();
    idt_load();

    pic_initialize();
    irq_initialize();
    pic_unmask_irq(0);
    pic_unmask_irq(1);
    pit_initialize(100);

    __asm__ volatile ("sti");

    kprintf("Interrupts enabled (PIT 100 Hz, keyboard IRQ1)\n");

    return KERNEL_STATUS_OK;
}

void kernel_main(void)
{
    kernel_status_t status = kernel_initialize();

    if (status != KERNEL_STATUS_OK)
    {
        kernel_panic("kernel initialization failed");
    }

    kernel_test_run();
}
