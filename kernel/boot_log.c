#include "boot_log.h"

#include "boot_info.h"
#include "kprintf.h"
#include "memory.h"
#include "serial.h"
#include "vm_layout.h"

#define BOOT_MEMORY_MAP_ADDRESS       0x0000A000
#define BOOT_MEMORY_MAP_COUNT_ADDRESS 0x0000AFF0

extern unsigned char bss_start;
extern unsigned char kernel_end;

void boot_log_start(const char* kind)
{
    serial_initialize();

    kprintf("\nMyOS %skernel starting\n", kind);
    kprintf("Kernel image %p - %p (physical 0x00010000 - %p), bss %p - %p\n",
            (void*)(uintptr_t)(KERNEL_VIRTUAL_BASE + 0x10000), (void*)&kernel_end,
            (void*)(uintptr_t)VIRT_TO_PHYS(&kernel_end), (void*)&bss_start, (void*)&kernel_end);
}

void boot_log_memory_map(void)
{
    const memory_region_t* regions = (const memory_region_t*)PHYS_TO_VIRT(BOOT_MEMORY_MAP_ADDRESS);

    uint16_t count = *(const uint16_t*)PHYS_TO_VIRT(BOOT_MEMORY_MAP_COUNT_ADDRESS);

    kprintf("Firmware: %s\n", boot_info_firmware() == BOOT_FIRMWARE_UEFI ? "UEFI" : "BIOS");
    kprintf("E820 memory map (%u entries):\n", count);

    for (uint16_t i = 0; i < count; ++i)
    {
        kprintf("  %016llx - %016llx  type %u\n", (unsigned long long)regions[i].base,
                (unsigned long long)(regions[i].base + regions[i].length - 1),
                (unsigned)regions[i].type);
    }
}

void boot_log_physical_memory(void)
{
    kprintf("Physical memory: RAM ends at %llx, %u of %u pages free (%u KiB)\n",
            (unsigned long long)memory_get_usable_end(), (unsigned)memory_get_free_pages(),
            (unsigned)memory_get_total_pages(), (unsigned)(memory_get_free_pages() * 4));
}
