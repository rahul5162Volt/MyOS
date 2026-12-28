#ifndef KERNEL_TEST_BOOT_H
#define KERNEL_TEST_BOOT_H

/* Booting from a disk the kernel has no driver for. */

int test_boot_memory(void);
int test_boot_disk_choice(void);
int test_boot_info(void);
int test_boot_kernel_file(void);

#endif
