#include "kernel_test_session.h"

#include <stdint.h>

#include "console/screen.h"
#include "keyboard.h"
#include "kprintf.h"
#include "memory.h"
#include "process/program.h"
#include "string.h"
#include "time/timer.h"

#define TEST_WAIT_MS     5000
#define TEST_ENTER       0x1C
#define TEST_BACKSPACE   0x0E
#define TEST_SHIFT       0x2A
#define TEST_QUOTE       0x28
#define TEST_RELEASE_BIT 0x80
#define TEST_ESCAPE      0x01
#define TEST_S           0x1F
#define TEST_CTRL        0x1D
#define TEST_DOWN        0x50
#define TEST_EXTENDED    0xE0
/* Scancodes of the keys that print a character are below this. */
#define TEST_CODES 0x3A

/* The program being typed at. */
static process_t* test_program;

/*
 * Waits until what was typed has been read, or the program has exited and
 * leaves the last key's release behind. 0 if neither happens in time.
 */
static int test_drain(void)
{
    uint64_t give_up = timer_uptime_ms() + TEST_WAIT_MS;

    while (keyboard_pending() && test_program->live_threads != 0)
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
        uint8_t code = *text == '\n'     ? TEST_ENTER
                       : *text == '\b'   ? TEST_BACKSPACE
                       : *text == '\033' ? TEST_ESCAPE
                                         : 0;

        if (*text == '\023' || *text == '\016')
        {
            uint8_t before = *text == '\023' ? TEST_CTRL : TEST_EXTENDED;

            keyboard_handle_scancode(before);
            int typed = test_key(*text == '\023' ? TEST_S : TEST_DOWN);

            if (before == TEST_CTRL)
            {
                keyboard_handle_scancode(TEST_CTRL | TEST_RELEASE_BIT);
            }

            if (!typed || !test_drain())
            {
                return 0;
            }

            continue;
        }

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

int test_run_typed(const char* arguments, uint32_t count, uint32_t size, const char* keys,
                   int exit_code)
{
    char path[32] = "/bin/";

    strlcpy(&path[5], arguments, sizeof(path) - 9);
    strlcpy(&path[strlen(path)], ".elf", 5);

    uint32_t pages = memory_get_free_pages();
    int code = -1;

    keyboard_flush();
    screen_mute(1);

    int ok = program_start_args(path, arguments, count, size, &test_program) == 0;

    if (ok)
    {
        ok = test_type(keys);

        uint64_t give_up = timer_uptime_ms() + TEST_WAIT_MS;

        while (test_program->live_threads != 0 && timer_uptime_ms() < give_up)
        {
            timer_sleep_ms(1);
        }

        /* A program that did not end is ended, so that the tests go on. */
        if (test_program->live_threads != 0)
        {
            ok = 0;

            for (thread_t* thread = test_program->threads; thread != 0;
                 thread = thread->process_next)
            {
                thread_kill(thread);
            }
        }

        ok = process_wait(test_program, &code) && ok && code == exit_code;
    }

    screen_mute(0);
    keyboard_flush();

    if (!ok || memory_get_free_pages() != pages)
    {
        kprintf("%s: exit code %d, pages %u then %u\n", path, code, (unsigned)pages,
                (unsigned)memory_get_free_pages());
        return 0;
    }

    return 1;
}
