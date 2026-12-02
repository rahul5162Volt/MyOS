#include "kernel.h"
#include "kernel_panic.h"
#include "kernel_status.h"
#include "interrupts/idt.h"
#include "interrupts/irq.h"
#include "interrupts/pic.h"
#include "interrupts/pit.h"
#include "memory.h"
#include "memory_boot.h"
#include "diagnostics/kernel_test.h"

#include "framebuffer.h"
#include "video_info.h"

static kernel_status_t kernel_initialize(void)
{
    memory_initialize_from_bootloader();

    const video_info_t* video_info =
        (const video_info_t*)VIDEO_INFO_ADDRESS;

    framebuffer_init(
        video_info->framebuffer,
        video_info->pitch,
        video_info->width,
        video_info->height,
        video_info->bpp
    );

    idt_initialize();
    idt_load();

    pic_initialize();
    irq_initialize();
    pic_unmask_irq(0);
    pic_unmask_irq(1);
    pit_initialize(100);

    __asm__ volatile ("sti");

    return KERNEL_STATUS_OK;
}

void kernel_main(void)
{
    kernel_status_t status = kernel_initialize();

    if (status != KERNEL_STATUS_OK)
    {
        kernel_panic();
    }

    kernel_test_run();
}
