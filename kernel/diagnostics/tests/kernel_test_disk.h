#ifndef KERNEL_TEST_DISK_H
#define KERNEL_TEST_DISK_H

/*
 * Disk tests. Writing needs the scratch disk (tools/scratch_disk.asm);
 * without it the tests that need it are skipped, and say so in the log.
 */

/* The block layer refuses ranges past the end of a device. */
int test_disk_block_bounds(void);

/* The boot disk is found and its sectors read back as they were loaded. */
int test_disk_read(void);

/* Data written to the scratch disk reads back, up to its last sector. */
int test_disk_write(void);

/* Two threads use the disk at once without mixing their data. */
int test_disk_threads(void);

#endif
