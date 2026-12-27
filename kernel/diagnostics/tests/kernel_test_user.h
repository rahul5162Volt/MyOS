#ifndef KERNEL_TEST_USER_H
#define KERNEL_TEST_USER_H

/* A program runs in ring 3 and can use its stack and data. */
int test_user_mode_entry(void);

/* Privileged instructions, port I/O and bad memory accesses end only it. */
int test_user_mode_faults(void);

/* Ring 3 threads are preempted and keep their state (esp0 per thread). */
int test_user_mode_preemption(void);

/* Running and ending programs leaks nothing. */
int test_user_mode_memory_freed(void);

#endif
