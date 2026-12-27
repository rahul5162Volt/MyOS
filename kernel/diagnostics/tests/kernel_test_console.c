#include "kernel_test_console.h"

#include <stdint.h>

#include "console/console.h"
#include "kprintf.h"
#include "sched/thread.h"
#include "string.h"

/* Writer ids no program can have. */
#define TEST_WRITER 0xFFFF0000u

#define TEST_THREADS 3
#define TEST_ROUNDS  3

static void test_write(uint32_t writer, const char* text)
{
    console_write(TEST_WRITER + writer, text, (uint32_t)strlen(text));
}

static int test_line_is(uint32_t index, const char* text)
{
    const char* line = console_line(index);
    size_t length = strlen(text);

    return strlen(line) == length && memcmp(line, text, length) == 0;
}

int test_console_lines_apart(void)
{
    console_clear();

    test_write(0, "ha");
    test_write(0, "lf");
    test_write(1, "other\n");
    test_write(0, "rest\n");

    int ok = test_line_is(0, "half") && test_line_is(1, "other") && test_line_is(2, "rest");

    console_clear();

    return ok;
}

int test_console_log_apart(void)
{
    console_clear();

    test_write(0, "before");
    kprintf("console test: kernel message\n");
    test_write(0, "after\n");

    int ok = test_line_is(0, "before") && test_line_is(1, "after");

    console_clear();

    return ok;
}

/* Prints each line in two halves and gives up the CPU in between. */
static void test_printer(void* argument)
{
    uint32_t number = (uint32_t)(uintptr_t)argument;
    char start[] = "?<";
    char end[] = ">?\n";

    start[0] = end[1] = (char)('a' + number);

    for (int i = 0; i < TEST_ROUNDS; ++i)
    {
        test_write(number, start);
        thread_yield();
        test_write(number, end);
        thread_yield();
    }
}

int test_console_threads(void)
{
    thread_t* threads[TEST_THREADS];
    int ok = 1;

    console_clear();

    for (uint32_t i = 0; i < TEST_THREADS; ++i)
    {
        threads[i] = thread_create("printer", test_printer, (void*)(uintptr_t)i);
        ok = ok && threads[i] != 0;
    }

    for (uint32_t i = 0; i < TEST_THREADS; ++i)
    {
        thread_join(threads[i]);
    }

    uint32_t halves = 0;

    for (uint32_t i = 0; i < CONSOLE_LINES; ++i)
    {
        const char* line = console_line(i);
        size_t length = strlen(line);

        /* Every half on a line carries the same letter. */
        for (size_t at = 0; at < length; at += 2)
        {
            char letter = line[0] == '>' ? line[1] : line[0];
            char half = line[at] == '>' ? line[at + 1] : line[at];

            ok = ok && half == letter;
            ++halves;
        }
    }

    console_clear();

    /* Nothing lost: the lines all fit in the scrollback. */
    return ok && halves == TEST_THREADS * TEST_ROUNDS * 2;
}
