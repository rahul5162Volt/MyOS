#ifndef KERNEL_TEST_DISK_H
#define KERNEL_TEST_DISK_H

/*
 * Disk tests. Writing needs the scratch disk (tools/scratch_disk.asm);
 * without it the tests that need it are skipped, and say so in the log.
 */

#include "block.h"

/* The disk that may be written to, or 0. */
block_device_t* test_scratch_disk(void);

/*
 * Whether the volume at `volume_lba` holds this kernel: the kernels are
 * in its reserved sectors (boot/boot_volume.inc).
 */
int test_volume_has_kernel(block_device_t* disk, uint32_t volume_lba);

/* The block layer refuses ranges past the end of a device. */
int test_disk_block_bounds(void);

/* The boot disk is found and its sectors read back as they were loaded. */
int test_disk_read(void);

/* Data written to the scratch disk reads back, up to its last sector. */
int test_disk_write(void);

/* Two threads use the disk at once without mixing their data. */
int test_disk_threads(void);

/*
 * Sectors read twice come from memory; writes still reach the disk at
 * once, and nothing stale is kept.
 */
int test_disk_cache(void);

/* A failed transfer is tried again, a few times and no more. */
int test_disk_retry(void);

/* A disk's time limit lasts as long as it says, with interrupts off too. */
int test_disk_wait_time(void);

/* An AHCI command carries the right registers and memory regions. */
int test_disk_ahci_command(void);

/* A SATA disk recovers from a refused command. Passes without one. */
int test_disk_ahci_recovery(void);

/* A disk of zeros, so with no volume on it. Not registered. */
block_device_t* test_blank_disk(void);

#endif
