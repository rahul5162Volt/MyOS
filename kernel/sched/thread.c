#include "thread.h"

#include "cpu/cpu.h"
#include "cpu/gdt.h"
#include "heap.h"
#include "kernel_panic.h"
#include "paging.h"
#include "process/process.h"
#include "string.h"
#include "sync/sync.h"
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
    } while (thread != scheduler_current);

    /* Round robin: the first ready thread after the current one. */
    thread_t* next = 0;

    for (thread = scheduler_current->next; thread != scheduler_current; thread = thread->next)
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
            return; /* nothing else to run: keep going */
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

    /*
     * The TSS points at the running thread's kernel stack. "main" has
     * no stack of its own and never enters ring 3.
     */
    if (next->stack != 0)
    {
        gdt_set_kernel_stack((uint32_t)(uintptr_t)next->stack + THREAD_STACK_SIZE);
    }

    /* Kernel stacks are in the shared half, so this is safe here. */
    paging_switch_directory(next->process != 0 ? next->process->page_directory
                                               : paging_get_directory_physical());

    fpu_save(&previous->fpu);
    fpu_restore(&next->fpu);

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
    return thread_create_in(scheduler_current->process, name, entry, argument);
}

thread_t* thread_create_in(struct process* process, const char* name, thread_entry_t entry,
                           void* argument)
{
    /* Off throughout, so that a killed thread can't leak a half-made one. */
    uint32_t flags = cpu_irq_save();

    thread_t* thread = (thread_t*)kcalloc(1, sizeof(thread_t));

    if (thread == 0)
    {
        cpu_irq_restore(flags);
        return 0;
    }

    thread->stack = kmalloc(THREAD_STACK_SIZE);

    if (thread->stack == 0)
    {
        kfree(thread);
        cpu_irq_restore(flags);
        return 0;
    }

    thread_set_name(thread, name);
    thread->entry = entry;
    fpu_reset_state(&thread->fpu);
    thread->argument = argument;

    /*
     * Build the stack context_switch expects to pop:
     *   edi, esi, ebx, ebp, return address (thread_trampoline)
     */
    uint32_t* stack_top = (uint32_t*)((uint8_t*)thread->stack + THREAD_STACK_SIZE);

    *--stack_top = (uint32_t)(uintptr_t)thread_trampoline;
    *--stack_top = 0; /* ebp */
    *--stack_top = 0; /* ebx */
    *--stack_top = 0; /* esi */
    *--stack_top = 0; /* edi */

    thread->esp = (uint32_t)(uintptr_t)stack_top;

    thread->id = scheduler_next_id++;
    thread->state = THREAD_READY;

    /* Insert right after the current thread. */
    thread->next = scheduler_current->next;
    scheduler_current->next = thread;
    ++scheduler_count;

    if (process != 0)
    {
        thread->process = process;
        thread->process_next = process->threads;
        process->threads = thread;
        ++process->live_threads;
    }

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

/* Interrupts must be off. */
static void thread_mark_dead(thread_t* thread)
{
    thread->state = THREAD_DEAD;
    sync_thread_ended(thread);

    if (thread->joiner != 0 && thread->joiner->state == THREAD_BLOCKED)
    {
        thread->joiner->state = THREAD_READY;
    }

    process_t* process = thread->process;

    if (process != 0 && --process->live_threads == 0 && process->waiter != 0 &&
        process->waiter->state == THREAD_BLOCKED)
    {
        process->waiter->state = THREAD_READY;
    }
}

void thread_kill(thread_t* thread)
{
    if (thread == 0 || thread == scheduler_current || thread == &scheduler_main_thread ||
        thread == scheduler_idle)
    {
        return;
    }

    uint32_t flags = cpu_irq_save();

    if (thread->state != THREAD_DEAD)
    {
        /* Nothing may wake or point at it once it has been freed. */
        thread_t* other = scheduler_current;

        do
        {
            if (other->joiner == thread)
            {
                other->joiner = 0;
            }

            other = other->next;
        } while (other != scheduler_current);

        process_forget_waiter(thread);
        thread_mark_dead(thread);
    }

    cpu_irq_restore(flags);
}

void thread_exit(void)
{
    __asm__ volatile("cli");

    if (scheduler_current == &scheduler_main_thread || scheduler_current == scheduler_idle)
    {
        kernel_panic("scheduler: main or idle thread tried to exit");
    }

    thread_mark_dead(scheduler_current);

    schedule();

    kernel_panic("scheduler: dead thread was scheduled");
}

void thread_join(thread_t* thread)
{
    /* Only its own process may join a process thread (see process_wait). */
    if (thread == 0 || (thread->process != 0 && thread->process != scheduler_current->process))
    {
        return;
    }

    thread_reap(thread);
}

void thread_reap(thread_t* thread)
{
    if (thread == 0 || thread == scheduler_current || thread == &scheduler_main_thread ||
        thread == scheduler_idle)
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

    if (thread->process != 0)
    {
        thread_t** link = &thread->process->threads;

        while (*link != thread)
        {
            link = &(*link)->process_next;
        }

        *link = thread->process_next;
    }

    kfree(thread->stack);
    kfree(thread);

    cpu_irq_restore(flags);
}

uint32_t scheduler_thread_count(void)
{
    return scheduler_count;
}

uint32_t scheduler_list_threads(thread_info_t* list, uint32_t capacity)
{
    uint32_t flags = cpu_irq_save();
    uint32_t count = 0;
    const thread_t* thread = &scheduler_main_thread;

    do
    {
        if (count == capacity)
        {
            break;
        }

        thread_info_t* info = &list[count++];

        info->id = thread->id;
        info->pid = thread->process ? thread->process->pid : 0;
        memcpy(info->name, thread->name, sizeof(info->name));
        info->state = thread->state;
        info->ticks_run = thread->ticks_run;

        thread = thread->next;
    } while (thread != &scheduler_main_thread);

    cpu_irq_restore(flags);
    return count;
}
