#ifndef THREAD_H
#define THREAD_H

#include <stdint.h>

/*
 * Kernel threads with a preemptive round-robin scheduler.
 *
 * Every thread has its own kernel stack. The timer interrupt calls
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
    THREAD_BLOCKED,     /* waiting in thread_join */
    THREAD_DEAD
} thread_state_t;

typedef void (*thread_entry_t)(void* argument);

typedef struct thread
{
    uint32_t id;
    char name[THREAD_NAME_LENGTH];
    thread_state_t state;

    uint32_t esp;               /* saved stack pointer while switched out */
    void* stack;                /* kmalloc'd stack (0 for "main") */

    uint64_t wake_tick;         /* THREAD_SLEEPING: when to wake */
    struct thread* joiner;      /* thread waiting for this one to exit */

    thread_entry_t entry;
    void* argument;

    uint64_t ticks_run;         /* time slices this thread has used */

    struct thread* next;        /* circular list of all threads */
} thread_t;

void scheduler_initialize(void);
int scheduler_is_running(void);

/* Called by the timer on every tick (interrupts disabled). */
void scheduler_tick(void);

/* Starts a new thread. Returns 0 if out of memory. */
thread_t* thread_create(const char* name, thread_entry_t entry, void* argument);

thread_t* thread_current(void);

void thread_yield(void);
void thread_sleep_until(uint64_t wake_tick);

/* Ends the calling thread. Returning from the entry function does the same. */
void thread_exit(void) __attribute__((noreturn));

/*
 * Waits for `thread` to finish, then frees it. Every thread must be
 * joined exactly once, or its stack stays allocated.
 */
void thread_join(thread_t* thread);

uint32_t scheduler_thread_count(void);

#endif
