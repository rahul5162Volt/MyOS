#include "kernel.h"
#include "kernel_panic.h"
#include "kernel_status.h"
#include "ahci.h"
#include "ata.h"
#include "block_cache.h"
#include "boot_disk.h"
#include "pci.h"
#include "xhci.h"
#include "ps2.h"
#include "mouse.h"
#include "vfs.h"
#include "kprintf.h"
#include "serial.h"
#include "cpu/fpu.h"
#include "arch.h"
#include "cpu.h"
#include "interrupts/idt.h"
#include "interrupts/irq.h"
#include "time/timer.h"
#include "sched/thread.h"
#include "memory.h"
#include "memory_boot.h"
#include "paging.h"
#include "vm_layout.h"
#include "heap.h"
#include "home.h"

#include "framebuffer.h"
#include "video_info.h"
#include "boot_info.h"

/* Top of the kernel stack: physical 0x90000 (see boot/memory.inc). */
#define KERNEL_STACK_TOP ((uintptr_t)PHYS_TO_VIRT(0x90000))

#define BOOT_MEMORY_MAP_ADDRESS       0x0000A000
#define BOOT_MEMORY_MAP_COUNT_ADDRESS 0x0000AFF0

extern unsigned char bss_start;
extern unsigned char kernel_end;

static void kernel_log_memory_map(void)
{
    const memory_region_t* regions = (const memory_region_t*)PHYS_TO_VIRT(BOOT_MEMORY_MAP_ADDRESS);

    uint16_t count = *(const uint16_t*)PHYS_TO_VIRT(BOOT_MEMORY_MAP_COUNT_ADDRESS);

    kprintf("E820 memory map (%u entries):\n", count);

    for (uint16_t i = 0; i < count; ++i)
    {
        kprintf("  %016llx - %016llx  type %u\n", regions[i].base,
                regions[i].base + regions[i].length - 1, (unsigned)regions[i].type);
    }
}

static kernel_status_t kernel_initialize(void)
{
    serial_initialize();

    kprintf("\nMyOS kernel starting\n");
    kprintf("Kernel image %p - %p (physical 0x00010000 - %p), bss %p - %p\n", PHYS_TO_VIRT(0x10000),
            (void*)&kernel_end, (void*)(uintptr_t)VIRT_TO_PHYS(&kernel_end), (void*)&bss_start,
            (void*)&kernel_end);

    arch_initialize(KERNEL_STACK_TOP);
    kprintf("GDT and TSS loaded\n");

    kprintf("Firmware: %s\n", boot_info_firmware() == BOOT_FIRMWARE_UEFI ? "UEFI" : "BIOS");
    kernel_log_memory_map();

    if (!memory_initialize_from_bootloader())
    {
        kernel_panic("no usable memory for the page bitmaps");
    }

    kprintf("Physical memory: RAM ends at %llx, %u of %u pages free (%u KiB)\n",
            memory_get_usable_end(), (unsigned)memory_get_free_pages(),
            (unsigned)memory_get_total_pages(), (unsigned)(memory_get_free_pages() * 4));

    const video_info_t* video_info = (const video_info_t*)VIDEO_INFO_ADDRESS;

    uint32_t framebuffer_size = (uint32_t)video_info->pitch * video_info->height;

    /*
     * Interrupts are still off here, so a fault during setup can only
     * come from the code below. The framebuffer is mapped before the
     * first draw; until then panics only reach the serial port.
     */
    if (!paging_initialize(memory_get_usable_end()))
    {
        kernel_panic("paging: out of memory for page tables");
    }

    void* framebuffer = paging_map_device(video_info->framebuffer, framebuffer_size, PAGE_WRITABLE);

    if (framebuffer == 0)
    {
        kernel_panic("paging: could not map the framebuffer");
    }

    kprintf("Paging enabled: kernel at %p, RAM direct-mapped at %p, "
            "lower 3 GiB unmapped, %u pages free after page tables\n",
            PHYS_TO_VIRT(0x10000), (void*)KERNEL_VIRTUAL_BASE, (unsigned)memory_get_free_pages());

    framebuffer_init((uint32_t)(uintptr_t)framebuffer, video_info->pitch, video_info->width,
                     video_info->height, video_info->bpp);

    kprintf("Framebuffer %ux%ux%u, physical %p mapped at %p, pitch %u\n", video_info->width,
            video_info->height, video_info->bpp, (void*)video_info->framebuffer, framebuffer,
            video_info->pitch);

    if (!heap_initialize(KERNEL_HEAP_BASE, KERNEL_HEAP_SIZE))
    {
        kernel_panic("heap: initialization failed");
    }

    kprintf("Kernel heap at %p, may grow to %u MiB\n", (void*)KERNEL_HEAP_BASE,
            (unsigned)(KERNEL_HEAP_SIZE >> 20));

    idt_initialize();
    idt_load();

    irq_initialize();

    /*
     * Before the devices start talking: the IO-APIC drops an edge that
     * arrives while its input is masked. Nothing is delivered until sti.
     */
    irq_enable(1);
    irq_enable(12);

    ps2_initialize();
    mouse_set_bounds(video_info->width, video_info->height);
    timer_initialize();

    fpu_initialize();
    scheduler_initialize();

    cpu_interrupts_enable();

    timer_calibrate();

    kprintf("Interrupts enabled (timer %u Hz, keyboard IRQ1), scheduler running\n",
            (unsigned)TIMER_HZ);

    pci_initialize();
    xhci_initialize();

    block_cache_initialize();
    ata_initialize();
    ahci_initialize();
    boot_disk_initialize();

    if (vfs_mount_boot())
    {
        kprintf("Mounted the disk volume at /\n");
    }
    else
    {
        kprintf("No FAT volume found, nothing mounted at /\n");
    }

    return KERNEL_STATUS_OK;
}

void kernel_main(void)
{
    kernel_status_t status = kernel_initialize();

    if (status != KERNEL_STATUS_OK)
    {
        kernel_panic("kernel initialization failed");
    }

    home_run();
}
