#ifndef BOOT_INFO_H
#define BOOT_INFO_H

/*
 * What the loader leaves in low memory besides the video info and the
 * memory map. Keep in sync with boot/memory.inc.
 */

#include <stdint.h>

#include "memory/vm_layout.h"

#define BOOT_RSDP_ADDRESS     0x9020 /* physical ACPI root pointer, or 0 */
#define BOOT_FIRMWARE_ADDRESS 0x9024
#define BOOT_FIRMWARE_BIOS    0
#define BOOT_FIRMWARE_UEFI    1

static inline uint32_t boot_info_rsdp(void)
{
    return *(const uint32_t*)PHYS_TO_VIRT(BOOT_RSDP_ADDRESS);
}

static inline uint32_t boot_info_firmware(void)
{
    return *(const uint32_t*)PHYS_TO_VIRT(BOOT_FIRMWARE_ADDRESS);
}

#endif
