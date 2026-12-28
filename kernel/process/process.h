#ifndef PROCESS_H
#define PROCESS_H

#include <stdint.h>

#include "sched/thread.h"
#include "syscall/syscall_numbers.h" /* process_info_t */
#include "vfs.h"

/*
 * A process is a PID, a page directory of its own, a list of threads
 * and a table of open files. Processes share the kernel half of memory and nothing else.
 * A thread of a process runs either kernel code (ring 0) or a program
 * in its own memory (ring 3). A CPU exception in ring 3 ends the whole
 * process, with exit code PROCESS_EXIT_FAULT(vector).
 *
 * Kernel threads belong to no process (thread->process is 0) and run in
 * the kernel's own page directory. PID 0 means "the kernel".
 *
 * A process is over when its last thread has ended. Like threads, every
 * process must be waited for exactly once; process_wait() is what frees
 * its memory. There are no parent/child links yet, so ending a process
 * does not wait for the processes it created.
 */

/* Exit code of a process that the CPU exception `vector` ended. */
#define PROCESS_EXIT_FAULT(vector) (-256 - (int)(vector))

typedef struct process
{
    uint32_t pid;
    char name[THREAD_NAME_LENGTH];
    uintptr_t page_directory; /* physical address (CR3 value) */

    thread_t* threads;     /* linked by thread->process_next */
    uint32_t live_threads; /* those that haven't ended */
    int exit_code;         /* 0 unless process_exit() set it */
    thread_t* waiter;      /* thread in process_wait */

    vfs_files_t files;  /* what its file calls have open */
    uint32_t heap_size; /* bytes mapped from SYSCALL_HEAP_BASE; whole pages */

    int wide; /* runs a 64-bit program */

    uint32_t window; /* the app window it runs in, 0 for none (app_window.h) */

    struct process* next; /* list of all processes */
} process_t;

/* A new process with empty memory and no threads. 0 if out of memory. */
process_t* process_create(const char* name);

/*
 * Gives the process zeroed memory at [address, address + size). address
 * must be page-aligned, not in page 0 and below 0xC0000000; size is
 * rounded up to whole pages. flags is 0 (read-only) or PAGE_WRITABLE.
 * Returns 0 on a bad range, an overlap or out of memory. Pages mapped
 * before a failure stay with the process and are freed with it.
 */
int process_map_memory(process_t* process, uintptr_t address, uint32_t size, uint32_t flags);

/*
 * Maps device memory, writable, at [address, ...): address page-aligned,
 * physical keeps its offset in the page. Mapping the same again is fine.
 * Returns 0 on a bad range, an overlap or out of memory.
 */
int process_map_device(process_t* process, uintptr_t address, uint32_t physical, uint32_t size);

/*
 * Grows the program's heap by at least `bytes`, in whole pages. Returns
 * the address where it ended before, or 0 if that would pass
 * SYSCALL_HEAP_MAX or memory ran out.
 */
uint32_t process_grow_heap(process_t* process, uint32_t bytes);

/* Starts a thread in the process. 0 if out of memory. */
thread_t* process_start_thread(process_t* process, const char* name, thread_entry_t entry,
                               void* argument);

/*
 * Copies into memory the process has mapped, read-only pages included
 * (this is how a program gets loaded). Returns 0, having copied
 * nothing, if any of the range is not mapped.
 */
int process_write_memory(process_t* process, uintptr_t address, const void* data, uint32_t size);

/*
 * Copies out of memory the process has mapped. Returns 0, having
 * copied nothing, if any of the range is not mapped (which includes
 * every kernel address).
 */
int process_read_memory(const process_t* process, uintptr_t address, void* buffer, uint32_t size);

/*
 * Like process_write_memory(), but for a system call's results: it
 * also returns 0 if any of the range is read-only for the program.
 */
int process_copy_to(process_t* process, uintptr_t address, const void* data, uint32_t size);

/* Whether the program may write all of [address, address + size). */
int process_memory_writable(const process_t* process, uintptr_t address, uint32_t size);

/*
 * Starts a thread that runs in ring 3 from `entry` with its stack
 * pointer at `stack_top`; both are addresses in the process. All other
 * registers start at zero. 0 if out of memory or out of range.
 */
thread_t* process_start_user_thread(process_t* process, const char* name, uintptr_t entry,
                                    uintptr_t stack_top);

/* The caller's process, or 0 for a kernel thread. */
process_t* process_current(void);

/* Ends the calling process: the caller and every other thread of it. */
void process_exit(int exit_code) __attribute__((noreturn));

/*
 * Waits until the process is over, then frees its threads, its memory
 * and the process itself, and writes its exit code if exit_code isn't 0.
 * A process without threads is over already. Returns 0 (and does
 * nothing) if `process` is the caller's own or is being waited for.
 */
int process_wait(process_t* process, int* exit_code);

uint32_t process_count(void);

/* Describes the process `index` places down the list. Returns 0 past its end. */
int process_get_info(uint32_t index, process_info_t* info);

/* For thread_kill(): the thread no longer waits for any process. */
void process_forget_waiter(const thread_t* thread);

#endif
