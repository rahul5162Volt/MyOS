#ifndef KERNEL_TEST_FAT_H
#define KERNEL_TEST_FAT_H

/*
 * FAT tests. All but the last read the files on the scratch disk
 * (tools/scratch_disk.asm) and are skipped without it.
 */

/* The volume on the scratch disk mounts; the boot disk has none. */
int test_fat_mount(void);

/* Files are found by long and short names, in any case, in subdirectories. */
int test_fat_names(void);

/* Listings show each file once, across clusters, without deleted entries. */
int test_fat_directories(void);

/* A file in two pieces reads back whole and from any offset. */
int test_fat_large_file(void);

/* Broken cluster chains give errors, not endless loops. */
int test_fat_damaged(void);

#endif
