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

/* System calls (int 0x80). */
int test_syscall_basics(void);
int test_syscall_read_key(void);
int test_syscall_time(void);
int test_syscall_write(void);
int test_syscall_exit(void);
int test_syscall_bad_gate(void);

/* A program creates, writes, reads back and deletes a file. */
int test_syscall_file_write(void);

/* A program opens, reads, stats and lists files. */
int test_syscall_files(void);

/* A bad pointer in a file call ends the program. */
int test_syscall_file_pointers(void);

/* Two programs print in turn (the v0.2 goal). */
int test_syscall_two_programs(void);

/* A bad pointer in a system call ends the program, not the kernel. */
int test_isolation_bad_pointers(void);

/* A program can't read, write or run kernel memory. */
int test_isolation_kernel_memory(void);

/* A program can't reach another process's memory. */
int test_isolation_other_process(void);

/* Programs running at once keep their own floating-point registers. */
int test_user_float_registers(void);

/* A floating-point error a program unmasked ends only that program. */
int test_user_float_fault(void);

/* Ending one program leaves the others running. */
int test_isolation_neighbor(void);

#endif
