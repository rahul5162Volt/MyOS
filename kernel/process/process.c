#include "process.h"

#include "console/app_window.h"
#include "console/screen.h"
#include "arch.h"
#include "cpu.h"
#include "heap.h"
#include "kernel_panic.h"
#include "memory.h"
#include "paging.h"
#include "syscall/syscall_numbers.h"
#include "string.h"
#include "vm_layout.h"

static process_t* process_list;
static uint32_t process_next_pid = 1;
static uint32_t process_total;

process_t* process_create(const char* name)
{
    /* Off throughout, so that a killed thread can't leak a half-made one. */
    uint32_t flags = cpu_irq_save();

    process_t* process = (process_t*)kcalloc(1, sizeof(process_t));

    if (process == 0)
    {
        cpu_irq_restore(flags);
        return 0;
    }

    process->page_directory = paging_create_address_space();

    if (process->page_directory == 0)
    {
        kfree(process);
        cpu_irq_restore(flags);
        return 0;
    }

    /* kcalloc left the last byte 0, so the name stays terminated. */
    for (uint32_t i = 0; name != 0 && i < THREAD_NAME_LENGTH - 1 && name[i] != '\0'; ++i)
    {
        process->name[i] = name[i];
    }

    process->pid = process_next_pid++;
    process->next = process_list;
    process_list = process;
    ++process_total;

    cpu_irq_restore(flags);

    return process;
}

/* Whether [address, address + size) lies where programs may have memory. */
static int process_range_valid(uintptr_t address, uint64_t size)
{
    return address <= PROGRAM_SPACE_END && size <= PROGRAM_SPACE_END - address;
}

int process_map_memory(process_t* process, uintptr_t address, uint32_t size, uint32_t flags)
{
    if (process == 0 || size == 0 || address < MEMORY_PAGE_SIZE ||
        (address & (MEMORY_PAGE_SIZE - 1)) != 0 || !process_range_valid(address, size))
    {
        return 0;
    }

    uint32_t pages = (size - 1) / MEMORY_PAGE_SIZE + 1;

    for (uint32_t i = 0; i < pages; ++i)
    {
        /*
         * One page per critical section: the page allocator has no lock,
         * and other threads of the process may be mapping too.
         */
        uint32_t irq_flags = cpu_irq_save();

        /* Below the direct-map limit, so the kernel can fill it. */
        void* page = memory_allocate_page_below(KERNEL_DIRECT_MAP_PHYSICAL_LIMIT);
        int mapped = 0;

        if (page != 0)
        {
            memset(PHYS_TO_VIRT(page), 0, MEMORY_PAGE_SIZE);

            mapped = paging_map_user_page(process->page_directory, address + i * MEMORY_PAGE_SIZE,
                                          (uintptr_t)page, flags & PAGE_WRITABLE);

            if (!mapped)
            {
                memory_free_page(page);
            }
        }

        cpu_irq_restore(irq_flags);

        if (!mapped)
        {
            return 0;
        }
    }

    return 1;
}

int process_map_device(process_t* process, uintptr_t address, uint32_t physical, uint32_t size)
{
    uint32_t offset = physical % MEMORY_PAGE_SIZE;

    if (process == 0 || size == 0 || address < MEMORY_PAGE_SIZE ||
        address % MEMORY_PAGE_SIZE != 0 || !process_range_valid(address, (uint64_t)offset + size))
    {
        return 0;
    }

    uint32_t pages = (offset + size - 1) / MEMORY_PAGE_SIZE + 1;
    int mapped = 1;
    uint32_t irq_flags = cpu_irq_save();

    for (uint32_t i = 0; mapped && i < pages; ++i)
    {
        uint32_t page = address + i * MEMORY_PAGE_SIZE;

        mapped = paging_user_shared(process->page_directory, page) ||
                 paging_map_user_page(process->page_directory, page,
                                      physical - offset + i * MEMORY_PAGE_SIZE,
                                      PAGE_WRITABLE | PAGE_SHARED);
    }

    cpu_irq_restore(irq_flags);

    return mapped;
}

uint32_t process_grow_heap(process_t* process, uint32_t bytes)
{
    uint32_t end = SYSCALL_HEAP_BASE + process->heap_size;

    if (bytes > SYSCALL_HEAP_MAX - process->heap_size)
    {
        return 0;
    }

    uint32_t grow = (bytes + MEMORY_PAGE_SIZE - 1) & ~(uint32_t)(MEMORY_PAGE_SIZE - 1);

    /* Page by page, so that what got mapped is counted even if memory runs out. */
    for (uint32_t done = 0; done < grow; done += MEMORY_PAGE_SIZE)
    {
        if (!process_map_memory(process, end + done, MEMORY_PAGE_SIZE, PAGE_WRITABLE))
        {
            return 0;
        }

        process->heap_size += MEMORY_PAGE_SIZE;
    }

    return end;
}

thread_t* process_start_thread(process_t* process, const char* name, thread_entry_t entry,
                               void* argument)
{
    if (process == 0)
    {
        return 0;
    }

    return thread_create_in(process, name, entry, argument);
}

/* Whether every page of [address, address + size) is mapped (and writable, if asked). */
static int process_range_mapped(const process_t* process, uintptr_t address, uint32_t size,
                                int writable)
{
    if (process == 0 || !process_range_valid(address, size))
    {
        return 0;
    }

    uintptr_t end = address + size;
    uintptr_t physical;

    for (uintptr_t page = address & ~(uintptr_t)(MEMORY_PAGE_SIZE - 1); size != 0 && page < end;
         page += MEMORY_PAGE_SIZE)
    {
        /* Device memory is outside the direct map the kernel copies through. */
        if (!paging_translate_user(process->page_directory, page, &physical) ||
            paging_user_shared(process->page_directory, page) ||
            (writable && !paging_user_writable(process->page_directory, page)))
        {
            return 0;
        }
    }

    return 1;
}

/* Copies between a checked range of the process and a kernel buffer. */
static void process_copy(const process_t* process, uintptr_t address, uint8_t* buffer,
                         uint32_t size, int to_process)
{
    while (size != 0)
    {
        uint32_t chunk = MEMORY_PAGE_SIZE - (address & (MEMORY_PAGE_SIZE - 1));
        uintptr_t physical = 0;

        if (chunk > size)
        {
            chunk = size;
        }

        paging_translate_user(process->page_directory, address, &physical);

        if (to_process)
        {
            memcpy(PHYS_TO_VIRT(physical), buffer, chunk);
        }
        else
        {
            memcpy(buffer, PHYS_TO_VIRT(physical), chunk);
        }

        address += chunk;
        buffer += chunk;
        size -= chunk;
    }
}

int process_write_memory(process_t* process, uintptr_t address, const void* data, uint32_t size)
{
    /* Check the whole range first, so a bad one changes nothing. */
    if (!process_range_mapped(process, address, size, 0))
    {
        return 0;
    }

    process_copy(process, address, (uint8_t*)data, size, 1);

    return 1;
}

int process_read_memory(const process_t* process, uintptr_t address, void* buffer, uint32_t size)
{
    if (!process_range_mapped(process, address, size, 0))
    {
        return 0;
    }

    process_copy(process, address, (uint8_t*)buffer, size, 0);

    return 1;
}

int process_memory_writable(const process_t* process, uintptr_t address, uint32_t size)
{
    return process_range_mapped(process, address, size, 1);
}

int process_copy_to(process_t* process, uintptr_t address, const void* data, uint32_t size)
{
    return process_memory_writable(process, address, size) &&
           process_write_memory(process, address, data, size);
}

static void process_user_thread(void* argument)
{
    (void)argument;

    thread_t* self = thread_current();

    cpu_enter_user_mode(self->user_entry, self->user_stack, self->process->wide);
}

thread_t* process_start_user_thread(process_t* process, const char* name, uintptr_t entry,
                                    uintptr_t stack_top)
{
    if (process == 0 || entry >= PROGRAM_SPACE_END || stack_top > PROGRAM_SPACE_END)
    {
        return 0;
    }

    /* Off, so the thread can't run before it knows where to go. */
    uint32_t flags = cpu_irq_save();

    thread_t* thread = thread_create_in(process, name, process_user_thread, 0);

    if (thread != 0)
    {
        thread->user_entry = entry;
        thread->user_stack = stack_top;
    }

    cpu_irq_restore(flags);

    return thread;
}

process_t* process_current(void)
{
    return thread_current()->process;
}

void process_exit(int exit_code)
{
    cpu_irq_save();

    process_t* process = process_current();

    if (process == 0)
    {
        kernel_panic("process: a kernel thread called process_exit");
    }

    process->exit_code = exit_code;

    for (thread_t* thread = process->threads; thread != 0; thread = thread->process_next)
    {
        thread_kill(thread); /* skips the caller */
    }

    thread_exit();
}

int process_wait(process_t* process, int* exit_code)
{
    if (process == 0 || process == process_current())
    {
        return 0;
    }

    uint32_t flags = cpu_irq_save();

    if (process->waiter != 0)
    {
        cpu_irq_restore(flags);
        return 0;
    }

    process->waiter = thread_current();

    while (process->live_threads != 0)
    {
        thread_current()->state = THREAD_BLOCKED;
        thread_yield();
    }

    /*
     * Interrupts stay off until everything is freed: the caller's own
     * process could otherwise kill it halfway through.
     */

    /* All dead, so this doesn't block. */
    while (process->threads != 0)
    {
        thread_reap(process->threads);
    }

    if (exit_code != 0)
    {
        *exit_code = process->exit_code;
    }

    vfs_close_all(&process->files);
    screen_release(process->pid);
    app_window_owner_gone(process->pid);
    paging_destroy_address_space(process->page_directory);

    process_t** link = &process_list;

    while (*link != process)
    {
        link = &(*link)->next;
    }

    *link = process->next;
    --process_total;

    kfree(process);

    cpu_irq_restore(flags);

    return 1;
}

uint32_t process_count(void)
{
    return process_total;
}

int process_get_info(uint32_t index, process_info_t* info)
{
    uint32_t flags = cpu_irq_save();
    const process_t* process = process_list;

    while (process != 0 && index != 0)
    {
        process = process->next;
        --index;
    }

    if (process != 0)
    {
        memset(info, 0, sizeof(*info));
        info->pid = process->pid;
        info->threads = process->live_threads;
        strlcpy(info->name, process->name, sizeof(info->name));
    }

    cpu_irq_restore(flags);

    return process != 0;
}

void process_forget_waiter(const thread_t* thread)
{
    for (process_t* process = process_list; process != 0; process = process->next)
    {
        if (process->waiter == thread)
        {
            process->waiter = 0;
        }
    }
}
