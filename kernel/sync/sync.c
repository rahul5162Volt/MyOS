#include "sync.h"

#include "cpu/cpu.h"
#include "kernel_panic.h"
#include "time/timer.h"

/* Interrupts must be off for all the static functions here. */

static void wait_queue_remove(wait_queue_t* queue, thread_t* thread)
{
    thread_t* previous = 0;

    for (thread_t* item = queue->head; item != 0; item = item->wait_next)
    {
        if (item == thread)
        {
            if (previous != 0)
            {
                previous->wait_next = item->wait_next;
            }
            else
            {
                queue->head = item->wait_next;
            }

            if (queue->tail == item)
            {
                queue->tail = previous;
            }

            break;
        }

        previous = item;
    }

    thread->wait_next = 0;
    thread->waiting_on = 0;
}

/* Wakes the longest waiter and returns it, or 0 if there is none. */
static thread_t* wait_queue_pop(wait_queue_t* queue)
{
    thread_t* thread = queue->head;

    if (thread != 0)
    {
        wait_queue_remove(queue, thread);
        thread->state = THREAD_READY;
    }

    return thread;
}

/* Queues the caller. It still has to give up the CPU. */
static void wait_queue_add(wait_queue_t* queue, thread_t* self)
{
    if (cpu_irqs_enabled())
    {
        kernel_panic("sync: sleeping with interrupts on");
    }

    self->wait_next = 0;
    self->waiting_on = queue;

    if (queue->tail != 0)
    {
        queue->tail->wait_next = self;
    }
    else
    {
        queue->head = self;
    }

    queue->tail = self;
}

void wait_queue_sleep(wait_queue_t* queue)
{
    thread_t* self = thread_current();

    wait_queue_add(queue, self);

    /* Something else may mark us ready (a child ending): stay queued. */
    while (self->waiting_on == queue)
    {
        self->state = THREAD_BLOCKED;
        thread_yield();
    }
}

int wait_queue_sleep_until(wait_queue_t* queue, uint64_t wake_tick)
{
    thread_t* self = thread_current();

    wait_queue_add(queue, self);

    while (self->waiting_on == queue && timer_ticks() < wake_tick)
    {
        thread_sleep_until(wake_tick);
    }

    if (self->waiting_on != queue)
    {
        return 1;
    }

    wait_queue_remove(queue, self);

    return 0;
}

void wait_queue_wake_one(wait_queue_t* queue)
{
    uint32_t flags = cpu_irq_save();
    wait_queue_pop(queue);
    cpu_irq_restore(flags);
}

void wait_queue_wake_all(wait_queue_t* queue)
{
    uint32_t flags = cpu_irq_save();

    while (wait_queue_pop(queue) != 0)
    {
    }

    cpu_irq_restore(flags);
}

static void mutex_give(mutex_t* mutex, thread_t* thread)
{
    mutex->owner = thread;
    mutex->held_next = thread->held_mutexes;
    thread->held_mutexes = mutex;
}

/* Passes the mutex to the longest waiter, if any. */
static void mutex_release(mutex_t* mutex)
{
    mutex_t** link = &mutex->owner->held_mutexes;

    while (*link != mutex)
    {
        link = &(*link)->held_next;
    }

    *link = mutex->held_next;
    mutex->owner = 0;

    thread_t* next = wait_queue_pop(&mutex->waiters);

    if (next != 0)
    {
        mutex_give(mutex, next);
    }
}

int mutex_try_lock(mutex_t* mutex)
{
    uint32_t flags = cpu_irq_save();
    int taken = mutex->owner == 0;

    if (taken)
    {
        mutex_give(mutex, thread_current());
    }

    cpu_irq_restore(flags);

    return taken;
}

void mutex_lock(mutex_t* mutex)
{
    uint32_t flags = cpu_irq_save();
    thread_t* self = thread_current();

    if (mutex->owner == self)
    {
        kernel_panic("sync: mutex locked twice by one thread");
    }

    if (mutex->owner == 0)
    {
        mutex_give(mutex, self);
    }
    else
    {
        /* mutex_release() makes us the owner before waking us. */
        wait_queue_sleep(&mutex->waiters);
    }

    cpu_irq_restore(flags);
}

int mutex_unlock(mutex_t* mutex)
{
    uint32_t flags = cpu_irq_save();
    int owned = mutex->owner == thread_current();

    if (owned)
    {
        mutex_release(mutex);
    }

    cpu_irq_restore(flags);

    return owned;
}

void semaphore_initialize(semaphore_t* semaphore, uint32_t count)
{
    semaphore->count = count;
    semaphore->waiters.head = 0;
    semaphore->waiters.tail = 0;
}

int semaphore_try_wait(semaphore_t* semaphore)
{
    uint32_t flags = cpu_irq_save();
    int taken = semaphore->count != 0;

    if (taken)
    {
        --semaphore->count;
    }

    cpu_irq_restore(flags);

    return taken;
}

void semaphore_wait(semaphore_t* semaphore)
{
    uint32_t flags = cpu_irq_save();

    if (!semaphore_try_wait(semaphore))
    {
        /* semaphore_post() hands its unit straight to us. */
        wait_queue_sleep(&semaphore->waiters);
        thread_current()->granted = 0;
    }

    cpu_irq_restore(flags);
}

void semaphore_post(semaphore_t* semaphore)
{
    uint32_t flags = cpu_irq_save();
    thread_t* next = wait_queue_pop(&semaphore->waiters);

    if (next != 0)
    {
        next->granted = semaphore;
    }
    else
    {
        ++semaphore->count;
    }

    cpu_irq_restore(flags);
}

void sync_thread_ended(thread_t* thread)
{
    if (thread->waiting_on != 0)
    {
        wait_queue_remove(thread->waiting_on, thread);
    }

    /* Killed after being handed a unit, before it could use it. */
    if (thread->granted != 0)
    {
        semaphore_t* semaphore = thread->granted;

        thread->granted = 0;
        semaphore_post(semaphore);
    }

    while (thread->held_mutexes != 0)
    {
        mutex_release(thread->held_mutexes);
    }
}
