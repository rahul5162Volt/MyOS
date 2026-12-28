#ifndef KERNEL_TEST_VFS_H
#define KERNEL_TEST_VFS_H

/*
 * The virtual filesystem, on the scratch disk's volume. Without that
 * disk the tests that need files are skipped.
 */

/*
 * Puts the scratch disk's volume at "/". Returns 0, having mounted
 * nothing, if there is no scratch disk.
 */
int test_vfs_mount_scratch(void);

/* Mounts again what the boot mounted. */
void test_vfs_restore(void);

int test_vfs_open_read(void);
int test_vfs_directories(void);
int test_vfs_errors(void);

#endif
