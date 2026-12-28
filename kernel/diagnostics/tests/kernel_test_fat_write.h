#ifndef KERNEL_TEST_FAT_WRITE_H
#define KERNEL_TEST_FAT_WRITE_H

/* Creating, writing and deleting files. */

/*
 * On the scratch disk's volume; skipped without that disk. Leaves
 * "/docs/notes/Written by MyOS.txt" for tools/check-fat-disk.sh to read.
 */
int test_fat_write(void);
int test_fat_folders(void);

/* On a small volume in memory, so it can be filled. */
int test_fat_full(void);

/* The same through the virtual filesystem, on the scratch disk. */
int test_vfs_write(void);

#endif
