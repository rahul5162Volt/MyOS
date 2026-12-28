#ifndef THREAD_H
#define THREAD_H

#include <stdint.h>

#include "cpu/fpu.h"

/*
 * Kernel threads with a preemptive round-robin scheduler.
 *
 * Every thread has its own kernel stack, which is also where the CPU
 * goes when an interrupt or fault arrives while it runs in ring 3. The timer interrupt calls
 * scheduler_tick() every 10 ms, which switches to the next ready
 * thread. A thread can also give up the CPU early with thread_yield()
 * or block with timer_sleep_ms() / thread_join().
 *
 * The code that called scheduler_initialize() (kernel_main) becomes the
 * first thread, "main". An idle thread runs only when nothing else can.
 */

#define THREAD_NAME_LENGTH 16
#define THREAD_STACK_SIZE  16384

typedef enum
{
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_SLEEPING,
    THREAD_BLOCKED, /* waiting for a thread, a process or a lock */
    THREAD_DEAD
} thread_state_t;

typedef void (*thread_entry_t)(void* argument);

struct process;    /* process/process.h */
struct wait_queue; /* sync/sync.h */
struct mutex;
struct semaphore;

typedef struct thread
{
    uint32_t id;
    char name[THREAD_NAME_LENGTH];
    thread_state_t state;

    uintptr_t stack_pointer; /* saved while switched out */
    fpu_state_t fpu;         /* and saved floating-point registers */
    void* stack;             /* kmalloc'd stack (0 for "main") */

    uint64_t wake_tick;    /* THREAD_SLEEPING: when to wake */
    struct thread* joiner; /* thread waiting for this one to exit */

    thread_entry_t entry;
    void* argument;

    uintptr_t user_entry; /* where a user thread enters user mode */
    uintptr_t user_stack; /* and the stack it starts with there */

    uint64_t ticks_run; /* time slices this thread has used */

    struct thread* next; /* circular list of all threads */

    /* Used by sync/. */
    struct wait_queue* waiting_on; /* queue the thread sleeps in */
    struct thread* wait_next;      /* next sleeper in that queue */
    struct mutex* held_mutexes;
    struct semaphore* granted; /* unit handed over, not yet used */

    struct process* process;     /* 0 for a kernel thread */
    struct thread* process_next; /* next thread of the same process */
} thread_t;

void scheduler_initialize(void);
int scheduler_is_running(void);

/* Called by the timer on every tick (interrupts disabled). */
void scheduler_tick(void);

/*
 * Starts a new thread in the caller's process (or as a kernel thread if
 * the caller is one). Returns 0 if out of memory.
 */
thread_t* thread_create(const char* name, thread_entry_t entry, void* argument);

/* Same, but in `process` (0 for a kernel thread). */
thread_t* thread_create_in(struct process* process, const char* name, thread_entry_t entry,
                           void* argument);

/*
 * Stops another thread for good. It must still be joined. Anything it
 * had allocated by hand stays allocated.
 */
void thread_kill(thread_t* thread);

thread_t* thread_current(void);

void thread_yield(void);
void thread_sleep_until(uint64_t wake_tick);

/* Ends the calling thread. Returning from the entry function does the same. */
void thread_exit(void) __attribute__((noreturn));

/*
 * Waits for `thread` to finish, then frees it. Every kernel thread must
 * be joined exactly once, or its stack stays allocated. A thread of a
 * process may be joined only by that process (others are ignored);
 * process_wait() frees whatever wasn't.
 */
void thread_join(thread_t* thread);

/* thread_join() without the process check, for process_wait(). */
void thread_reap(thread_t* thread);

uint32_t scheduler_thread_count(void);

/* A copy of one thread's facts, safe to read after the thread is gone. */
typedef struct
{
    uint32_t id;
    uint32_t pid; /* 0 for a kernel thread */
    char name[THREAD_NAME_LENGTH];
    thread_state_t state;
    uint64_t ticks_run;
} thread_info_t;

/* Fills up to `capacity` entries, "main" first. Returns how many. */
uint32_t scheduler_list_threads(thread_info_t* list, uint32_t capacity);

#endif
