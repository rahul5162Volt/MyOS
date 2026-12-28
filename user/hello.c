/*
 * The first program loaded from disk. It also checks what the loader
 * set up: its exit code is HELLO_OK only if constants, initialized
 * data and zeroed data all arrived.
 */

#include "syscall.h"

#define HELLO_OK    42
#define HELLO_WRONG 1

static const char greeting[] = "Hello from a program on disk\n";

/* volatile: the values must come from memory, not from the compiler. */
static volatile uint32_t initialized = 0x600DF00D; /* .data */
static volatile uint32_t zeroed[2048];             /* .bss, two pages */

int main(void)
{
    int ok = initialized == 0x600DF00D;

    for (uint32_t i = 0; i < 2048; ++i)
    {
        ok = ok && zeroed[i] == 0;
    }

    /* A second copy running meanwhile must not see these. */
    initialized = 0;
    zeroed[2047] = 1;
    sys_sleep(30);
    ok = ok && initialized == 0 && zeroed[2047] == 1;

    sys_write(greeting, sizeof(greeting) - 1);

    return ok ? HELLO_OK : HELLO_WRONG;
}
