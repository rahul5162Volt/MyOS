#include "kernel_test_user.h"

#include <stdint.h>

#include "console/console.h"
#include "cpu.h"
#include "cpu/fpu.h"
#include "gdt.h"
#include "heap.h"
#include "interrupts/exception_vectors.h"
#include "keyboard.h"
#include "kernel_test_vfs.h"
#include "memory.h"
#include "paging.h"
#include "process/process.h"
#include "rtc.h"
#include "sched/thread.h"
#include "string.h"
#include "syscall/syscall_numbers.h"
#include "time/timer.h"
#include "vfs.h"

/* Keep USER_DATA in sync with user_programs.asm. */
#include "vm_layout.h"

#define USER_CODE  0x00400000u
#define USER_DATA  0x00500000u
#define USER_STACK 0x00600000u
#define STACK_SIZE (2 * MEMORY_PAGE_SIZE)

/*
 * Where the 32-bit kernel starts. A program has nothing there on either
 * kernel, and 32 bits can name it.
 */
#define ABOVE_PROGRAMS 0xC0000000u

typedef struct
{
    uint32_t cs_seen;
    uint32_t ss_seen;
    uint32_t stack_ok;
    uint32_t after;
    uint32_t stop;
    uint32_t count[2];
    uint32_t unused;
    uint32_t result[16];
    uint32_t letter;
    uint32_t address;
    uint32_t length;
} user_data_t;

#define USER_PROGRAM(name) extern const uint8_t user_program_##name[], user_program_##name##_end[]

USER_PROGRAM(report);
USER_PROGRAM(privileged);
USER_PROGRAM(port_io);
USER_PROGRAM(read_kernel);
USER_PROGRAM(write_code);
USER_PROGRAM(spin);
USER_PROGRAM(sys_basics);
USER_PROGRAM(sys_read_key);
USER_PROGRAM(sys_time);
USER_PROGRAM(sys_write);
USER_PROGRAM(sys_exit);
USER_PROGRAM(sys_bad_gate);
USER_PROGRAM(sys_print);
USER_PROGRAM(sys_bad_write);
USER_PROGRAM(sys_files);
USER_PROGRAM(sys_bad_path);
USER_PROGRAM(sys_bad_read);
USER_PROGRAM(sys_bad_stat);
USER_PROGRAM(sys_write_file);
USER_PROGRAM(sys_bad_file_write);
USER_PROGRAM(poke);
USER_PROGRAM(blind_write);
USER_PROGRAM(jump);
USER_PROGRAM(fpu_keep);
USER_PROGRAM(fpu_fault);

#define LOAD(name) \
    user_load(user_program_##name, (uint32_t)(user_program_##name##_end - user_program_##name))

/* A process with the program, a zeroed data page and a stack. */
static process_t* user_load(const uint8_t* code, uint32_t size)
{
    process_t* process = process_create("user");

    if (process == 0)
    {
        return 0;
    }

    if (!process_map_memory(process, USER_CODE, size, 0) ||
        !process_write_memory(process, USER_CODE, code, size) ||
        !process_map_memory(process, USER_DATA, MEMORY_PAGE_SIZE, PAGE_WRITABLE) ||
        !process_map_memory(process, USER_STACK, STACK_SIZE, PAGE_WRITABLE))
    {
        process_wait(process, 0);
        return 0;
    }

    return process;
}

static const volatile user_data_t* user_data(const process_t* process)
{
    uintptr_t physical = 0;

    paging_translate_user(process->page_directory, USER_DATA, &physical);

    return (const volatile user_data_t*)PHYS_TO_VIRT(physical);
}

/*
 * Runs a loaded program to its end. Copies out its data page first,
 * since process_wait frees it. Returns the exit code, or 0 on failure.
 */
static int user_run(process_t* process, user_data_t* result)
{
    if (process == 0)
    {
        return 0;
    }

    int started =
        process_start_user_thread(process, "user", USER_CODE, USER_STACK + STACK_SIZE) != 0;

    while (process->live_threads != 0)
    {
        timer_sleep_ms(10);
    }

    if (result != 0)
    {
        *result = *(const user_data_t*)user_data(process);
    }

    int code = 0;

    return process_wait(process, &code) && started ? code : 0;
}

int test_user_mode_entry(void)
{
    user_data_t result = {0};

    int code = user_run(LOAD(report), &result);

    return code == PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE) &&
           result.cs_seen == GDT_USER_CODE_SELECTOR && result.ss_seen == GDT_USER_DATA_SELECTOR &&
           result.stack_ok == 0x12345678;
}

static int user_expect_fault(process_t* process, int vector)
{
    user_data_t result = {0};

    return user_run(process, &result) == PROCESS_EXIT_FAULT(vector) && result.after == 0;
}

int test_user_mode_faults(void)
{
    uint32_t processes_before = process_count();

    return user_expect_fault(LOAD(privileged), EXCEPTION_GENERAL_PROTECTION) &&
           user_expect_fault(LOAD(port_io), EXCEPTION_GENERAL_PROTECTION) &&
           user_expect_fault(LOAD(read_kernel), EXCEPTION_PAGE_FAULT) &&
           user_expect_fault(LOAD(write_code), EXCEPTION_PAGE_FAULT) &&
           process_count() == processes_before;
}

/* Two programs, one of them with two threads, all spinning in ring 3. */
/* Two copies of fpu_keep at once. */
static int user_run_float_pair(void)
{
    process_t* processes[2] = {LOAD(fpu_keep), LOAD(fpu_keep)};
    uint32_t sse = (uint32_t)fpu_has_sse();
    int started = 1;

    /* Off, so both start in the same time slice. */
    uint32_t flags = cpu_irq_save();

    for (uint32_t i = 0; i < 2; ++i)
    {
        uint32_t letter = 'A' + i;

        started =
            processes[i] != 0 &&
            process_write_memory(processes[i], USER_DATA + __builtin_offsetof(user_data_t, letter),
                                 &letter, sizeof(letter)) &&
            process_write_memory(processes[i], USER_DATA + __builtin_offsetof(user_data_t, address),
                                 &sse, sizeof(sse)) &&
            process_start_user_thread(processes[i], "float", USER_CODE, USER_STACK + STACK_SIZE) !=
                0 &&
            started;
    }

    cpu_irq_restore(flags);

    int ok = started;

    for (int i = 0; i < 2; ++i)
    {
        if (processes[i] == 0)
        {
            continue;
        }

        while (processes[i]->live_threads != 0)
        {
            timer_sleep_ms(10);
        }

        ok = user_data(processes[i])->result[0] == 1 && ok;
        process_wait(processes[i], 0);
    }

    return ok;
}

/* The second round starts after the first has left values behind. */
int test_user_float_registers(void)
{
    return user_run_float_pair() && user_run_float_pair();
}

int test_user_float_fault(void)
{
    return user_expect_fault(LOAD(fpu_fault), EXCEPTION_X87);
}

int test_user_mode_preemption(void)
{
    process_t* first = LOAD(spin);
    process_t* second = LOAD(spin);

    /* The two threads of `first` use different pages of its stack. */
    int started =
        first != 0 && second != 0 &&
        process_start_user_thread(first, "a", USER_CODE, USER_STACK + STACK_SIZE) != 0 &&
        process_start_user_thread(first, "b", USER_CODE, USER_STACK + MEMORY_PAGE_SIZE) != 0 &&
        process_start_user_thread(second, "c", USER_CODE, USER_STACK + STACK_SIZE) != 0;

    int passed = 0;

    if (started)
    {
        timer_sleep_ms(100);

        const volatile user_data_t* one = user_data(first);
        const volatile user_data_t* two = user_data(second);
        uint32_t seen[3] = {one->count[0], one->count[1], two->count[0]};

        timer_sleep_ms(100);

        /* All three keep running, so each was preempted and resumed. */
        passed = seen[0] != 0 && seen[1] != 0 && seen[2] != 0 && one->count[0] != seen[0] &&
                 one->count[1] != seen[1] && two->count[0] != seen[2] && first->live_threads == 2 &&
                 second->live_threads == 1;
    }

    uint32_t stop = 1;
    int codes[2] = {0, 0};
    process_t* processes[2] = {first, second};

    for (int i = 0; i < 2; ++i)
    {
        process_write_memory(processes[i], USER_DATA + __builtin_offsetof(user_data_t, stop), &stop,
                             sizeof(stop));
        process_wait(processes[i], &codes[i]);
    }

    return passed && codes[0] == PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE) &&
           codes[1] == PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE);
}

int test_user_mode_memory_freed(void)
{
    heap_stats_t heap_before;
    heap_stats_t heap_after;
    int expected = PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE);

    /* The first round may grow the heap, which never shrinks. */
    if (user_run(LOAD(report), 0) != expected)
    {
        return 0;
    }

    uint32_t pages_before = memory_get_free_pages();
    heap_get_stats(&heap_before);

    for (int i = 0; i < 10; ++i)
    {
        if (user_run(LOAD(report), 0) != expected)
        {
            return 0;
        }
    }

    heap_get_stats(&heap_after);

    return memory_get_free_pages() == pages_before &&
           heap_after.used_bytes == heap_before.used_bytes && heap_check();
}

/* Index of the newest console line equal to `text`, or -1. */
static int console_find(const char* text)
{
    for (int i = CONSOLE_LINES - 1; i >= 0; --i)
    {
        const char* line = console_line((uint32_t)i);
        size_t length = strlen(text);

        if (strlen(line) == length && memcmp(line, text, length) == 0)
        {
            return i;
        }
    }

    return -1;
}

int test_syscall_read_key(void)
{
    keyboard_flush();

    process_t* process = LOAD(sys_read_key);

    if (process == 0)
    {
        return 0;
    }

    thread_t* thread =
        process_start_user_thread(process, "user", USER_CODE, USER_STACK + STACK_SIZE);

    if (thread == 0)
    {
        process_wait(process, 0);
        return 0;
    }

    timer_sleep_ms(50);

    /* The program sleeps in read_key until something is typed. */
    int ok = thread->state == THREAD_BLOCKED;

    keyboard_handle_scancode(0x23); /* h */
    keyboard_handle_scancode(0xA3);

    while (process->live_threads != 0)
    {
        timer_sleep_ms(10);
    }

    user_data_t data = *(const user_data_t*)user_data(process);
    int code = 0;

    ok = process_wait(process, &code) && ok && code == 7 &&
         KEY_EVENT_CODE(data.result[0]) == 0x23 && KEY_EVENT_ASCII(data.result[0]) == 'h' &&
         KEY_EVENT_FLAGS(data.result[0]) == 0 && KEY_EVENT_FLAGS(data.result[1]) == KEY_RELEASED;

    keyboard_flush();

    return ok;
}

int test_syscall_time(void)
{
    rtc_time_t now;
    user_data_t data = {0};

    if (!rtc_read(&now))
    {
        return 0;
    }

    int code = user_run(LOAD(sys_time), &data);

    /* The program asked within a moment of the kernel's own reading. */
    return code == 7 && data.result[0] - rtc_unix_seconds(&now) <= 2;
}

int test_syscall_basics(void)
{
    user_data_t data = {0};
    process_t* process = LOAD(sys_basics);
    uint32_t pid = process != 0 ? process->pid : 0;

    int code = user_run(process, &data);

    return code == 0x34 && data.result[0] == pid && data.result[2] == 0 &&
           data.result[3] - data.result[1] >= 100 &&
           data.result[4] == (uint32_t)SYSCALL_ERROR_UNKNOWN_CALL && data.result[5] == 1;
}

int test_syscall_write(void)
{
    user_data_t data = {0};

    /* This program ends with exit(0), which user_run can't tell apart
     * from a failure to start, so the results have to show it ran. */
    if (user_run(LOAD(sys_write), &data) != 0 || data.result[0] != 18)
    {
        return 0;
    }

    return data.result[6] == 0 && data.result[7] == 9 && data.result[8] == SYSCALL_WRITE_MAX &&
           console_find("hello from ring 3") >= 0 && console_find("split ok") >= 0;
}

int test_syscall_exit(void)
{
    uint32_t threads_before = scheduler_thread_count();
    process_t* process = LOAD(sys_exit);

    int started =
        process != 0 &&
        process_start_user_thread(process, "spin", USER_CODE, USER_STACK + STACK_SIZE) != 0 &&
        process_start_user_thread(process, "exit", USER_CODE, USER_STACK + MEMORY_PAGE_SIZE) != 0;

    int code = 0;

    return process_wait(process, &code) && started && code == 7 &&
           scheduler_thread_count() == threads_before;
}

int test_syscall_bad_gate(void)
{
    return user_expect_fault(LOAD(sys_bad_gate), EXCEPTION_GENERAL_PROTECTION);
}

int test_syscall_two_programs(void)
{
    process_t* processes[2] = {LOAD(sys_print), LOAD(sys_print)};
    int started = 1;

    /* Off, so both start in the same time slice. */
    uint32_t flags = cpu_irq_save();

    for (uint32_t i = 0; i < 2; ++i)
    {
        uint32_t letter = 'A' + i;

        started =
            process_write_memory(processes[i], USER_DATA + __builtin_offsetof(user_data_t, letter),
                                 &letter, sizeof(letter)) &&
            process_start_user_thread(processes[i], "print", USER_CODE, USER_STACK + STACK_SIZE) !=
                0 &&
            started;
    }

    cpu_irq_restore(flags);

    int codes[2] = {-1, -1};

    for (int i = 0; i < 2; ++i)
    {
        process_wait(processes[i], &codes[i]);
    }

    char line[] = "program ?: line ?";
    int at[2][3];

    for (int program = 0; program < 2; ++program)
    {
        for (int number = 0; number < 3; ++number)
        {
            line[8] = (char)('A' + program);
            line[16] = (char)('1' + number);
            at[program][number] = console_find(line);

            if (at[program][number] < 0)
            {
                return 0;
            }
        }
    }

    /* In turn: both print line N before either prints line N + 1. */
    for (int number = 0; number < 2; ++number)
    {
        for (int program = 0; program < 2; ++program)
        {
            if (at[program][number] > at[0][number + 1] || at[program][number] > at[1][number + 1])
            {
                return 0;
            }
        }
    }

    return started && codes[0] == 0 && codes[1] == 0;
}

/* Puts the address (and length) a program goes after in its data page. */
static int user_aim(process_t* process, uint32_t address, uint32_t length)
{
    uint32_t target[2] = {address, length};

    return process_write_memory(process, USER_DATA + __builtin_offsetof(user_data_t, address),
                                target, sizeof(target));
}

/* Whether the program is ended by a page fault before it gets further. */
static int user_expect_killed(process_t* process, uint32_t address, uint32_t length)
{
    int aimed = user_aim(process, address, length);

    return user_expect_fault(process, EXCEPTION_PAGE_FAULT) && aimed;
}

int test_isolation_bad_pointers(void)
{
    static const uint32_t bad[][2] = {
        {0xC0010000, 16},        /* kernel memory */
        {0, 16},                 /* null */
        {0x00700000, 16},        /* unmapped */
        {USER_DATA + 0xFF0, 32}, /* runs off a page */
        {0xFFFFFFF0, 32},        /* wraps around */
    };
    uint32_t processes_before = process_count();

    for (uint32_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
    {
        if (!user_expect_killed(LOAD(sys_bad_write), bad[i][0], bad[i][1]))
        {
            return 0;
        }
    }

    return process_count() == processes_before;
}

/* Kernel memory a program goes after; it must still hold this after. */
static volatile uint32_t isolation_canary;

int test_isolation_kernel_memory(void)
{
    isolation_canary = 0x600DCAFE;

    uint32_t address = (uint32_t)(uintptr_t)&isolation_canary;

    return user_expect_killed(LOAD(poke), address, 0) &&
           user_expect_killed(LOAD(blind_write), address, 0) &&
           user_expect_killed(LOAD(jump), address, 0) && isolation_canary == 0x600DCAFE;
}

/* A program can't reach memory that only another process has. */
int test_isolation_other_process(void)
{
    const uint32_t address = 0x00700000;
    uint32_t secret = 0x5EC2E7;
    uint32_t seen = 0;
    process_t* owner = LOAD(report); /* never started */

    int passed = owner != 0 &&
                 process_map_memory(owner, address, MEMORY_PAGE_SIZE, PAGE_WRITABLE) &&
                 process_write_memory(owner, address, &secret, sizeof(secret)) &&
                 user_expect_killed(LOAD(poke), address, 0);

    /* With a page of its own there, a program sees only that one. */
    process_t* other = LOAD(poke);
    user_data_t data = {0};

    passed = passed && other != 0 &&
             process_map_memory(other, address, MEMORY_PAGE_SIZE, PAGE_WRITABLE) &&
             user_aim(other, address, 0);

    int code = user_run(other, &data);

    passed = passed && code == PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE) && data.after == 1 &&
             data.result[0] == 0 && process_read_memory(owner, address, &seen, sizeof(seen)) &&
             seen == secret;

    if (owner != 0)
    {
        process_wait(owner, 0);
    }

    return passed;
}

/* Ending one program leaves another that is running alone. */
int test_isolation_neighbor(void)
{
    process_t* neighbor = LOAD(spin);

    if (neighbor == 0)
    {
        return 0;
    }

    int passed =
        process_start_user_thread(neighbor, "neighbor", USER_CODE, USER_STACK + STACK_SIZE) != 0 &&
        user_expect_killed(LOAD(poke), 0xC0010000, 0) &&
        user_expect_killed(LOAD(sys_bad_write), 0, 16);

    if (passed)
    {
        uint32_t before = user_data(neighbor)->count[0];

        timer_sleep_ms(100);

        passed = user_data(neighbor)->count[0] != before && neighbor->live_threads == 1;
    }

    uint32_t stop = 1;
    int code = 0;

    process_write_memory(neighbor, USER_DATA + __builtin_offsetof(user_data_t, stop), &stop,
                         sizeof(stop));
    process_wait(neighbor, &code);

    return passed && code == PROCESS_EXIT_FAULT(EXCEPTION_INVALID_OPCODE);
}

/* Keep in sync with sys_files in user_programs.asm. */
#define FILE_PATH (USER_DATA + 128)
#define ROOT_PATH (USER_DATA + 160)
#define FILE_DATA 256
#define FILE_STAT 320
#define DIR_ENTRY 512

static int user_put_paths(process_t* process)
{
    return process_write_memory(process, FILE_PATH, "/HELLO.TXT", 11) &&
           process_write_memory(process, ROOT_PATH, "/", 2);
}

int test_syscall_files(void)
{
    if (!test_vfs_mount_scratch())
    {
        return 1;
    }

    heap_stats_t before;
    heap_stats_t after;

    heap_get_stats(&before);

    process_t* process = LOAD(sys_files);
    int started =
        process != 0 && user_put_paths(process) &&
        process_start_user_thread(process, "files", USER_CODE, USER_STACK + STACK_SIZE) != 0;

    while (process != 0 && process->live_threads != 0)
    {
        timer_sleep_ms(10);
    }

    int passed = 0;

    if (started)
    {
        uintptr_t physical = 0;

        paging_translate_user(process->page_directory, USER_DATA, &physical);

        const uint8_t* page = (const uint8_t*)PHYS_TO_VIRT(physical);
        const user_data_t* data = (const user_data_t*)page;
        const vfs_stat_t* stat = (const vfs_stat_t*)(page + FILE_STAT);
        const uint32_t* result = data->result;

        /* "Hello from FAT\n" is 15 bytes; the root has 7 entries. */
        passed = result[0] == 0 && result[1] == 6 && result[2] == 9 && result[3] == 0 &&
                 result[4] == 0 && result[5] == (uint32_t)VFS_ERROR_BAD_HANDLE && result[6] == 0 &&
                 memcmp(page + FILE_DATA, "Hello from FAT\n", 15) == 0 && stat->size == 15 &&
                 stat->type == VFS_TYPE_FILE && result[7] == 0 && result[8] == 0 &&
                 result[9] == 7 && result[10] == 1 &&
                 ((const vfs_dir_entry_t*)(page + DIR_ENTRY))->name[0] != '\0';
    }

    int code = 0;

    passed = process_wait(process, &code) && code == 7 && passed;

    /* The files it left open went with it. */
    heap_get_stats(&after);
    test_vfs_restore();

    return passed && after.used_bytes == before.used_bytes;
}

#define WRITTEN_PATH "/docs/notes/From a program.txt"

int test_syscall_file_write(void)
{
    if (!test_vfs_mount_scratch())
    {
        return 1;
    }

    vfs_delete(WRITTEN_PATH); /* left by an interrupted run */

    process_t* process = LOAD(sys_write_file);
    int started =
        process != 0 &&
        process_write_memory(process, FILE_PATH, WRITTEN_PATH, sizeof(WRITTEN_PATH)) &&
        process_write_memory(process, USER_DATA + FILE_STAT, "written\n", 8) &&
        process_start_user_thread(process, "writer", USER_CODE, USER_STACK + STACK_SIZE) != 0;

    while (process != 0 && process->live_threads != 0)
    {
        timer_sleep_ms(10);
    }

    int passed = 0;

    if (started)
    {
        uintptr_t physical = 0;

        paging_translate_user(process->page_directory, USER_DATA, &physical);

        const uint8_t* page = (const uint8_t*)PHYS_TO_VIRT(physical);
        const uint32_t* result = ((const user_data_t*)page)->result;

        passed = result[0] == 0 && result[1] == 5 && result[2] == 3 &&
                 result[3] == (uint32_t)VFS_ERROR_BUSY && result[4] == 0 && result[5] == 0 &&
                 result[6] == 8 && result[7] == (uint32_t)VFS_ERROR_NOT_WRITABLE &&
                 result[8] == 0 && result[9] == (uint32_t)VFS_ERROR_NOT_FOUND &&
                 memcmp(page + FILE_DATA, "written\n", 8) == 0;
    }

    int code = 0;

    passed = process_wait(process, &code) && code == 7 && passed;
    test_vfs_restore();

    return passed;
}

/* Runs one of the sys_bad_ programs against `address`. */
static int user_bad_file_call(process_t* process, uint32_t address)
{
    return process != 0 && user_put_paths(process) && user_aim(process, address, 0) &&
           user_expect_fault(process, EXCEPTION_PAGE_FAULT);
}

int test_syscall_file_pointers(void)
{
    if (!test_vfs_mount_scratch())
    {
        return 1;
    }

    /* Kernel memory, nothing at all, and the program's read-only code. */
    int passed = user_bad_file_call(LOAD(sys_bad_path), ABOVE_PROGRAMS) &&
                 user_bad_file_call(LOAD(sys_bad_path), 0) &&
                 user_bad_file_call(LOAD(sys_bad_read), ABOVE_PROGRAMS) &&
                 user_bad_file_call(LOAD(sys_bad_read), USER_CODE) &&
                 user_bad_file_call(LOAD(sys_bad_stat), USER_CODE);

    /* This one writes to "/HELLO.TXT" if let through, so it gets a file of its own. */
    process_t* writer = LOAD(sys_bad_file_write);

    passed = passed && writer != 0 &&
             process_write_memory(writer, FILE_PATH, "/docs/notes/bad.txt", 20) &&
             user_aim(writer, ABOVE_PROGRAMS, 0) &&
             user_expect_fault(writer, EXCEPTION_PAGE_FAULT) &&
             vfs_delete("/docs/notes/bad.txt") == 0;

    test_vfs_restore();

    return passed;
}
