#ifndef KERNEL_TEST_PROGRAM_H
#define KERNEL_TEST_PROGRAM_H

/* Loading programs from the FAT volume on the scratch disk. */
int test_program_run(void);
/* The programs on the boot disk's own volume. */
int test_boot_programs(void);
int test_program_memory(void);
int test_program_refused(void);
/* The C library and the heap call, checked by /bin/libtest.elf from ring 3. */
int test_program_library(void);

#endif
