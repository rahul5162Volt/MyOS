#ifndef BOOT_DISK_H
#define BOOT_DISK_H

/*
 * The disk MyOS started from. Stage 2 copies its FAT volume to RAM
 * through the BIOS. If a disk driver can also reach the disk itself,
 * that is used and saved files stay; if not (a USB stick), the RAM
 * copy is used and saved files are lost at power off.
 *
 * No other disk's volume is ever mounted: it may be the PC's own.
 */

#include "block.h"

/* Keep in sync with boot/layout.inc and boot/memory.inc. */
#define BOOT_DISK_VOLUME_START   1024
#define BOOT_DISK_VOLUME_SECTORS (2880 - BOOT_DISK_VOLUME_START)
#define BOOT_DISK_MEMORY         0x100000
#define BOOT_DISK_INFO_ADDRESS   0x9010 /* sectors the loader copied, or 0 */
#define BOOT_DISK_KERNEL_SECTOR  21     /* kernel.bin on the volume */

/* Registers the RAM copy as a block device. Call after the disk drivers. */
void boot_disk_initialize(void);

/* The RAM copy, or 0 if stage 2 could not make it. */
block_device_t* boot_disk_memory(void);

/* Whether the sector at `lba` starts a MyOS boot volume. */
int boot_disk_is_volume(block_device_t* device, uint32_t lba);

/* The disk to mount at "/", or 0. */
block_device_t* boot_disk_find(void);

#endif
