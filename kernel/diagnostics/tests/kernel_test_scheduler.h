#ifndef KERNEL_TEST_SCHEDULER_H
#define KERNEL_TEST_SCHEDULER_H

int test_timer_uptime(void);
int test_timer_sleep(void);
int test_thread_create_join(void);
int test_thread_preemption(void);
int test_thread_sleep_order(void);
int test_thread_many(void);

#endif
