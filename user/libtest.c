/*
 * Checks the C library from inside ring 3; the kernel diagnostics run
 * it. The exit code is 0, or the number of the first check that failed.
 */

#include <stdint.h>

#include "lib/string.h"
#include "stdio.h"
#include "stdlib.h"
#include "syscall.h"

#define CHECK(number, condition) \
    do                           \
    {                            \
        if (!(condition))        \
        {                        \
            return number;       \
        }                        \
    } while (0)

#define BLOCKS 64

static int check_strings(void)
{
    char text[8];

    CHECK(1, strcmp("abc", "abc") == 0 && strcmp("abc", "abd") < 0 && strcmp("b", "a") > 0);
    CHECK(2, strncmp("shell", "shelf", 4) == 0 && strncmp("a", "ab", 2) < 0);
    CHECK(3, strlcpy(text, "0123456789", sizeof(text)) == 10 && strcmp(text, "0123456") == 0);

    const char* path = "/bin/ls";

    CHECK(4, strchr(path, '/') == path && strrchr(path, '/') == path + 4);
    CHECK(5, strchr(path, 'x') == 0);
    CHECK(6, atoi(" -123x") == -123 && atoi("77") == 77);

    CHECK(7, snprintf(text, sizeof(text), "%s=%05d", "n", 42) == 7 && strcmp(text, "n=00042") == 0);
    CHECK(8, snprintf(text, 4, "%u", 123456u) == 6 && strcmp(text, "123") == 0);

    return 0;
}

/* Blocks of mixed sizes keep their bytes while others come and go. */
static int check_heap(void)
{
    uint8_t* block[BLOCKS];
    uint32_t size[BLOCKS];

    for (uint32_t i = 0; i < BLOCKS; ++i)
    {
        size[i] = 1 + (i * 977) % 5000;
        block[i] = (uint8_t*)malloc(size[i]);
        CHECK(20, block[i] != 0 && ((uintptr_t)block[i] % (2 * sizeof(void*))) == 0);
        memset(block[i], (int)i, size[i]);
    }

    for (uint32_t i = 0; i < BLOCKS; i += 2)
    {
        free(block[i]);
    }

    for (uint32_t i = 1; i < BLOCKS; i += 2)
    {
        block[i] = (uint8_t*)realloc(block[i], size[i] * 2);
        CHECK(21, block[i] != 0);

        for (uint32_t j = 0; j < size[i]; ++j)
        {
            CHECK(22, block[i][j] == (uint8_t)i);
        }

        free(block[i]);
    }

    /* Everything is free again: one large block reuses it without growing much. */
    int32_t end = sys_sbrk(0);
    uint8_t* large = (uint8_t*)malloc(100000);

    CHECK(23, large != 0 && sys_sbrk(0) == end);
    free(large);

    uint32_t* zeroed = (uint32_t*)calloc(1000, sizeof(uint32_t));

    CHECK(24, zeroed != 0 && zeroed[0] == 0 && zeroed[999] == 0);
    free(zeroed);

    CHECK(25, malloc(0) == 0 && malloc(SYSCALL_HEAP_MAX + 1) == 0);
    CHECK(26, calloc(0x10000, 0x10000) == 0);
    CHECK(27, sys_sbrk(SYSCALL_HEAP_MAX) == SYSCALL_ERROR_NO_MEMORY);
    CHECK(28, sys_sbrk(0xFFFFFFFFu) == SYSCALL_ERROR_NO_MEMORY);

    /* The limit refused those without harming the heap. */
    uint8_t* after = (uint8_t*)malloc(200000);

    CHECK(29, after != 0);
    memset(after, 1, 200000);
    free(after);

    return 0;
}

/* volatile, so that the arithmetic happens when the program runs. */
static int check_decimals(void)
{
    volatile double third = 1.0 / 3.0;
    volatile float half = 2.5f;
    volatile double zero = 0.0;
    char text[64];

    snprintf(text, sizeof(text), "%.3f %f %.0f", third, -third, half * 3.0f);
    CHECK(40, strcmp(text, "0.333 -0.333333 8") == 0);

    snprintf(text, sizeof(text), "%7.2f|%-7.1f|%07.2f", half, half, -half);
    CHECK(41, strcmp(text, "   2.50|2.5    |-002.50") == 0);

    snprintf(text, sizeof(text), "%.2f %.9f %.0f", 9.999, 0.000000001, 1e19);
    CHECK(42, strcmp(text, "10.00 0.000000001 10000000000000000000") == 0);

    snprintf(text, sizeof(text), "%f %.1f %f %d", 1.0 / zero, -1.0 / zero, 1e20, 7);
    CHECK(43, strcmp(text, "inf -inf ovf 7") == 0);

    return 0;
}

/*
 * Starts another program, so argv crosses the kernel from this one. On
 * the 64-bit kernel the 32-bit build of this file runs a 64-bit hello.
 */
static int check_run(void)
{
    char name[] = "/bin/hello.elf";
    char* argv[] = {name, 0};
    int code = 0;

    CHECK(50, sys_run(name, argv, &code) == 0 && code == 42);

    return 0;
}

#ifdef __x86_64__
/*
 * `libtest high-pointer`: the address of valid memory plus 4 GiB. The
 * kernel must see all of it and end the program, not cut it to 32 bits
 * and accept it.
 */
static void pass_high_pointer(void)
{
    static const char text[] = "x";

    sys_write((const char*)((uintptr_t)text + 0x100000000ull), 1);
}
#endif

int main(int argc, char** argv)
{
#ifdef __x86_64__
    if (argc > 1 && strcmp(argv[1], "high-pointer") == 0)
    {
        pass_high_pointer();
        return 60;
    }

    int local = 0;

    /* A 64-bit program's stack, and so argv, is above 4 GiB. */
    CHECK(61, (uintptr_t)&local > 0xFFFFFFFFull && (uintptr_t)argv > 0xFFFFFFFFull);
#else
    (void)argc;
    (void)argv;
#endif

    int failed = check_strings();

    if (failed == 0)
    {
        failed = check_heap();
    }

    if (failed == 0)
    {
        failed = check_decimals();
    }

    if (failed == 0)
    {
        failed = check_run();
    }

    /* The diagnostics look for this exact line. */
    printf("libtest: %d %u %06x %-4s|\n", -42, 0xFFFFFFFFu, 0xBEEFu, "ok");

    return failed;
}
