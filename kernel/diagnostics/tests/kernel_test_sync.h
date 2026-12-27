#ifndef KERNEL_TEST_SYNC_H
#define KERNEL_TEST_SYNC_H

int test_sync_wait_queue(void);
int test_sync_mutex_exclusion(void);
int test_sync_mutex_blocking(void);
int test_sync_semaphore(void);
int test_sync_killed(void);

#endif
