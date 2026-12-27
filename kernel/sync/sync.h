#ifndef SYNC_H
#define SYNC_H

#include <stdint.h>

#include "sched/thread.h"

/*
 * Wait queues, mutexes and semaphores: a thread that has to wait is
 * blocked and uses no CPU until somebody wakes it. Waiters are served
 * in the order they arrived.
 *
 * A zeroed object is a valid empty queue, free mutex or semaphore with
 * a count of 0. An object must outlive the threads waiting on it.
 */

typedef struct wait_queue
{
    thread_t* head;             /* linked by thread->wait_next */
    thread_t* tail;
} wait_queue_t;

typedef struct mutex
{
    thread_t* owner;            /* 0 when free */
    struct mutex* held_next;    /* the owner's other mutexes */
    wait_queue_t waiters;
} mutex_t;

typedef struct semaphore
{
    uint32_t count;
    wait_queue_t waiters;
} semaphore_t;

/*
 * Blocks the caller until it is woken. Interrupts must be off, so that
 * no wake can slip in between checking a condition and sleeping:
 *
 *   uint32_t flags = cpu_irq_save();
 *   while (!condition)
 *       wait_queue_sleep(&queue);
 *   cpu_irq_restore(flags);
 */
void wait_queue_sleep(wait_queue_t* queue);

/*
 * wait_queue_sleep() that also ends at timer tick `wake_tick`. Returns
 * 0 if nobody woke the caller by then.
 */
int wait_queue_sleep_until(wait_queue_t* queue, uint64_t wake_tick);

/*
 * Safe in interrupt handlers. If the woken thread is killed before it
 * runs, the wake is lost: use wake_all where another waiter must see it.
 */
void wait_queue_wake_one(wait_queue_t* queue);
void wait_queue_wake_all(wait_queue_t* queue);

/*
 * Not recursive: locking a mutex twice panics. A thread that ends while
 * holding mutexes releases them, so the data behind one may be half
 * updated if its owner was killed.
 */
void mutex_lock(mutex_t* mutex);
int mutex_try_lock(mutex_t* mutex);     /* 0 if taken */
int mutex_unlock(mutex_t* mutex);       /* 0 if the caller doesn't own it */

void semaphore_initialize(semaphore_t* semaphore, uint32_t count);
void semaphore_wait(semaphore_t* semaphore);
int semaphore_try_wait(semaphore_t* semaphore);     /* 0 if count is 0 */
void semaphore_post(semaphore_t* semaphore);        /* safe in interrupts */

/* For the scheduler: the thread has ended. Interrupts must be off. */
void sync_thread_ended(thread_t* thread);

#endif
