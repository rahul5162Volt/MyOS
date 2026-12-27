#ifndef KERNEL_TEST_PROCESS_H
#define KERNEL_TEST_PROCESS_H

int test_process_create_exit(void);
int test_process_address_spaces(void);
int test_process_threads(void);
int test_process_exit_kills_threads(void);
int test_process_memory_freed(void);

#endif
