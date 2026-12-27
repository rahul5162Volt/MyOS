#include "thread.h"

#include "cpu/cpu.h"
#include "heap.h"
#include "kernel_panic.h"
#include "string.h"
#include "time/timer.h"

/* switch.asm */
extern void context_switch(uint32_t* old_esp, uint32_t new_esp);
extern void thread_trampoline(void);

static thread_t scheduler_main_thread;
static thread_t* scheduler_current;
static thread_t* scheduler_idle;
static int scheduler_running;
static uint32_t scheduler_next_id;
static uint32_t scheduler_count;

static void thread_set_name(thread_t* thread, const char* name)
{
    uint32_t i = 0;

    if (name != 0)
    {
        for (; i < THREAD_NAME_LENGTH - 1 && name[i] != '\0'; ++i)
        {
            thread->name[i] = name[i];
        }
    }

    thread->name[i] = '\0';
}

static void scheduler_idle_loop(void* argument)
{
    (void)argument;

    while (1)
    {
        cpu_halt();
    }
}

/*
 * Picks the next thread and switches to it. Interrupts must be off.
 * Returns when the calling thread is scheduled again.
 */
static void schedule(void)
{
    uint64_t now = timer_ticks();
    thread_t* thread = scheduler_current;

    /* Wake every sleeper whose time has come. */
    do
    {
        if (thread->state == THREAD_SLEEPING && now >= thread->wake_tick)
        {
            thread->state = THREAD_READY;
        }

        thread = thread->next;
    }
    while (thread != scheduler_current);

    /* Round robin: the first ready thread after the current one. */
    thread_t* next = 0;

    for (thread = scheduler_current->next; thread != scheduler_current;
         thread = thread->next)
    {
        if (thread->state == THREAD_READY && thread != scheduler_idle)
        {
            next = thread;
            break;
        }
    }

    if (next == 0)
    {
        if (scheduler_current->state == THREAD_RUNNING)
        {
            return;     /* nothing else to run: keep going */
        }

        next = scheduler_idle;
    }

    if (next == scheduler_current)
    {
        return;
    }

    thread_t* previous = scheduler_current;

    if (previous->state == THREAD_RUNNING)
    {
        previous->state = THREAD_READY;
    }

    next->state = THREAD_RUNNING;
    scheduler_current = next;

    context_switch(&previous->esp, next->esp);
}

/* Called from thread_trampoline on a new thread's first run. */
void thread_start(void)
{
    thread_t* self = scheduler_current;

    self->entry(self->argument);

    thread_exit();
}

void scheduler_initialize(void)
{
    uint32_t flags = cpu_irq_save();

    memset(&scheduler_main_thread, 0, sizeof(scheduler_main_thread));

    scheduler_main_thread.id = 0;
    thread_set_name(&scheduler_main_thread, "main");
    scheduler_main_thread.state = THREAD_RUNNING;
    scheduler_main_thread.next = &scheduler_main_thread;

    scheduler_current = &scheduler_main_thread;
    scheduler_next_id = 1;
    scheduler_count = 1;

    cpu_irq_restore(flags);

    scheduler_idle = thread_create("idle", scheduler_idle_loop, 0);

    if (scheduler_idle == 0)
    {
        kernel_panic("scheduler: cannot create the idle thread");
    }

    scheduler_running = 1;
}

int scheduler_is_running(void)
{
    return scheduler_running;
}

void scheduler_tick(void)
{
    if (!scheduler_running)
    {
        return;
    }

    ++scheduler_current->ticks_run;

    schedule();
}

thread_t* thread_create(const char* name, thread_entry_t entry, void* argument)
{
    thread_t* thread = (thread_t*)kcalloc(1, sizeof(thread_t));

    if (thread == 0)
    {
        return 0;
    }

    thread->stack = kmalloc(THREAD_STACK_SIZE);

    if (thread->stack == 0)
    {
        kfree(thread);
        return 0;
    }

    thread_set_name(thread, name);
    thread->entry = entry;
    thread->argument = argument;

    /*
     * Build the stack context_switch expects to pop:
     *   edi, esi, ebx, ebp, return address (thread_trampoline)
     */
    uint32_t* stack_top =
        (uint32_t*)((uint8_t*)thread->stack + THREAD_STACK_SIZE);

    *--stack_top = (uint32_t)(uintptr_t)thread_trampoline;
    *--stack_top = 0;   /* ebp */
    *--stack_top = 0;   /* ebx */
    *--stack_top = 0;   /* esi */
    *--stack_top = 0;   /* edi */

    thread->esp = (uint32_t)(uintptr_t)stack_top;

    uint32_t flags = cpu_irq_save();

    thread->id = scheduler_next_id++;
    thread->state = THREAD_READY;

    /* Insert right after the current thread. */
    thread->next = scheduler_current->next;
    scheduler_current->next = thread;
    ++scheduler_count;

    cpu_irq_restore(flags);

    return thread;
}

thread_t* thread_current(void)
{
    return scheduler_current;
}

void thread_yield(void)
{
    uint32_t flags = cpu_irq_save();
    schedule();
    cpu_irq_restore(flags);
}

void thread_sleep_until(uint64_t wake_tick)
{
    uint32_t flags = cpu_irq_save();

    if (timer_ticks() < wake_tick)
    {
        scheduler_current->wake_tick = wake_tick;
        scheduler_current->state = THREAD_SLEEPING;
        schedule();
    }

    cpu_irq_restore(flags);
}

void thread_exit(void)
{
    __asm__ volatile ("cli");

    if (scheduler_current == &scheduler_main_thread ||
        scheduler_current == scheduler_idle)
    {
        kernel_panic("scheduler: main or idle thread tried to exit");
    }

    scheduler_current->state = THREAD_DEAD;

    if (scheduler_current->joiner != 0)
    {
        scheduler_current->joiner->state = THREAD_READY;
    }

    schedule();

    kernel_panic("scheduler: dead thread was scheduled");
}

void thread_join(thread_t* thread)
{
    if (thread == 0 || thread == scheduler_current ||
        thread == &scheduler_main_thread || thread == scheduler_idle)
    {
        return;
    }

    uint32_t flags = cpu_irq_save();

    while (thread->state != THREAD_DEAD)
    {
        thread->joiner = scheduler_current;
        scheduler_current->state = THREAD_BLOCKED;
        schedule();
    }

    /* Unlink. It isn't running, so its stack can go. */
    thread_t* previous = scheduler_current;

    while (previous->next != thread)
    {
        previous = previous->next;
    }

    previous->next = thread->next;
    --scheduler_count;

    cpu_irq_restore(flags);

    kfree(thread->stack);
    kfree(thread);
}

uint32_t scheduler_thread_count(void)
{
    return scheduler_count;
}
