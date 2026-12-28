#include "kernel_test_shell.h"

#include <stdint.h>

#include "console/console.h"
#include "kernel_test_disk.h"
#include "kernel_test_vfs.h"
#include "keyboard.h"
#include "kprintf.h"
#include "memory.h"
#include "process/program.h"
#include "string.h"
#include "time/timer.h"

#define TEST_SHELL       "/bin/sh.elf"
#define TEST_WAIT_MS     5000
#define TEST_ENTER       0x1C
#define TEST_BACKSPACE   0x0E
#define TEST_SHIFT       0x2A
#define TEST_QUOTE       0x28
#define TEST_RELEASE_BIT 0x80
/* Scancodes of the keys that print a character are below this. */
#define TEST_CODES 0x3A

/* The shell being typed at. */
static process_t* test_shell;

/*
 * Waits until what was typed has been read, or the shell has exited and
 * leaves the last key's release behind. 0 if neither happens in time.
 */
static int test_drain(void)
{
    uint64_t give_up = timer_uptime_ms() + TEST_WAIT_MS;

    while (keyboard_pending() && test_shell->live_threads != 0)
    {
        if (timer_uptime_ms() > give_up)
        {
            return 0;
        }

        timer_sleep_ms(1);
    }

    return 1;
}

/*
 * Presses and releases one key, then waits until it has been read, so
 * that the queue can't overflow while a command runs. 0 if nothing
 * reads it in time.
 */
static int test_key(uint8_t code)
{
    keyboard_handle_scancode(code);
    keyboard_handle_scancode((uint8_t)(code | TEST_RELEASE_BIT));

    return test_drain();
}

/* Types `text`; '\n' is Enter and '\b' is Backspace. */
static int test_type(const char* text)
{
    for (; *text != '\0'; ++text)
    {
        uint8_t code = *text == '\n' ? TEST_ENTER : *text == '\b' ? TEST_BACKSPACE : 0;

        if (*text == '"')
        {
            keyboard_handle_scancode(TEST_SHIFT);
            int typed = test_key(TEST_QUOTE);
            keyboard_handle_scancode(TEST_SHIFT | TEST_RELEASE_BIT);

            /* The lookup below goes by the modifiers last read. */
            if (!typed || !test_drain())
            {
                return 0;
            }

            continue;
        }

        /* The other characters typed here need no Shift. */
        for (uint8_t i = 1; code == 0 && i < TEST_CODES; ++i)
        {
            if (keyboard_scancode_to_ascii(i) == *text)
            {
                code = i;
            }
        }

        if (code == 0 || !test_key(code))
        {
            return 0;
        }
    }

    return 1;
}

/* Whether the program output has a line that reads exactly `text`. */
static int test_shown(const char* text)
{
    for (uint32_t i = 0; i < CONSOLE_LINES; ++i)
    {
        if (strcmp(console_line(i), text) == 0)
        {
            return 1;
        }
    }

    return 0;
}

/*
 * Runs a shell, types `keys` (which must end it with "exit") and checks
 * that every line of `expected` is on the console and no memory is lost.
 */
static int test_session(const char* keys, const char* const* expected, uint32_t count)
{
    if (!test_vfs_mount_scratch())
    {
        return test_scratch_disk() == 0;
    }

    uint32_t pages = memory_get_free_pages();
    int code = -1;

    console_clear();
    keyboard_flush();

    int ok = program_start(TEST_SHELL, &test_shell) == 0;

    if (ok)
    {
        ok = test_type(keys);

        uint64_t give_up = timer_uptime_ms() + TEST_WAIT_MS;

        while (test_shell->live_threads != 0 && timer_uptime_ms() < give_up)
        {
            timer_sleep_ms(1);
        }

        /* A shell that did not exit is ended, so that the tests go on. */
        if (test_shell->live_threads != 0)
        {
            ok = 0;

            for (thread_t* thread = test_shell->threads; thread != 0; thread = thread->process_next)
            {
                thread_kill(thread);
            }
        }

        ok = process_wait(test_shell, &code) && ok && code == 0;
    }

    keyboard_flush();
    test_vfs_restore();

    for (uint32_t i = 0; i < count; ++i)
    {
        if (!test_shown(expected[i]))
        {
            kprintf("shell: missing line \"%s\"\n", expected[i]);
            ok = 0;
        }
    }

    if (!ok || memory_get_free_pages() != pages)
    {
        kprintf("shell: exit code %d, pages %u then %u\n", code, (unsigned)pages,
                (unsigned)memory_get_free_pages());
        return 0;
    }

    return 1;
}

int test_shell_commands(void)
{
    static const char* const expected[] = {
        "MyOS shell. Type help for the commands.",
        "myos> echo \"one  two\" three",
        "one  two three",
        "Hello from FAT",
        "     <dir>  docs",
        "  PID  THREADS  NAME",
        "nosuch: not found",
        "cat: /docs: is a directory",
    };

    /* The "x" is taken back with Backspace. */
    return test_session("echo \"one  two\" threx\be\n"
                        "cat hello.txt\n"
                        "ls /\n"
                        "ps\n"
                        "mem\n"
                        "nosuch\n"
                        "cat /docs\n"
                        "exit\n",
                        expected, sizeof(expected) / sizeof(expected[0]));
}

int test_shell_programs(void)
{
    static const char* const expected[] = {
        "Hello from a program on disk",
        "from a child",
        "myos> exit",
    };

    return test_session("hello\n"
                        "/bin/sh.elf -c echo from a child\n"
                        "sh -c echo from a child\n"
                        "exit\n",
                        expected, sizeof(expected) / sizeof(expected[0]));
}
