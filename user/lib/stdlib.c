#include "stdlib.h"

#include <stdint.h>

#include "lib/string.h"
#include "syscall.h"

/*
 * The heap is a row of blocks with no gaps, each a header followed by
 * its bytes, so a block's neighbor is found from its size. malloc takes
 * the first free block that fits and joins free neighbors on the way.
 */

/* What the compiler may assume of malloc's result: 16 bytes in 64-bit code. */
#ifdef __x86_64__
#define STDLIB_ALIGN 16u
#else
#define STDLIB_ALIGN 8u
#endif
#define STDLIB_GROW 0x10000u /* ask the kernel for at least this much */

typedef struct
{
    _Alignas(STDLIB_ALIGN) uint32_t size; /* of the bytes after it; a multiple of STDLIB_ALIGN */
    uint32_t used;
} stdlib_block_t;

static uint8_t* heap_start;
static uint8_t* heap_end;

static stdlib_block_t* stdlib_next(stdlib_block_t* block)
{
    return (stdlib_block_t*)((uint8_t*)(block + 1) + block->size);
}

static void stdlib_join(stdlib_block_t* block)
{
    stdlib_block_t* next = stdlib_next(block);

    while ((uint8_t*)next < heap_end && !next->used)
    {
        block->size += sizeof(*next) + next->size;
        next = stdlib_next(block);
    }
}

/* Cuts the block down to `size` if the rest can hold a block of its own. */
static void stdlib_split(stdlib_block_t* block, uint32_t size)
{
    if (block->size - size < sizeof(*block) + STDLIB_ALIGN)
    {
        return;
    }

    uint32_t rest = block->size - size - sizeof(*block);

    block->size = size;

    stdlib_block_t* next = stdlib_next(block);

    next->size = rest;
    next->used = 0;
}

/* Adds a free block of at least `size` bytes at the end of the heap. */
static int stdlib_grow(uint32_t size)
{
    uint32_t bytes = size + sizeof(stdlib_block_t);

    if (bytes < STDLIB_GROW)
    {
        bytes = STDLIB_GROW;
    }

    int32_t previous = sys_sbrk(bytes);

    if (previous < 0)
    {
        return 0;
    }

    /* The kernel rounds up to whole pages; ask where the heap ends now. */
    stdlib_block_t* block = (stdlib_block_t*)(uintptr_t)previous;

    heap_end = (uint8_t*)(uintptr_t)sys_sbrk(0);
    block->size = (uint32_t)(heap_end - (uint8_t*)(block + 1));
    block->used = 0;

    if (heap_start == 0)
    {
        heap_start = (uint8_t*)block;
    }

    return 1;
}

static stdlib_block_t* stdlib_find(uint32_t size)
{
    stdlib_block_t* block = (stdlib_block_t*)heap_start;

    while (block != 0 && (uint8_t*)block < heap_end)
    {
        if (!block->used)
        {
            stdlib_join(block);

            if (block->size >= size)
            {
                return block;
            }
        }

        block = stdlib_next(block);
    }

    return 0;
}

void* malloc(size_t size)
{
    if (size == 0 || size > SYSCALL_HEAP_MAX)
    {
        return 0;
    }

    uint32_t wanted = (size + STDLIB_ALIGN - 1) & ~(STDLIB_ALIGN - 1);
    stdlib_block_t* block = stdlib_find(wanted);

    if (block == 0)
    {
        if (!stdlib_grow(wanted))
        {
            return 0;
        }

        block = stdlib_find(wanted);
    }

    stdlib_split(block, wanted);
    block->used = 1;

    return block + 1;
}

void free(void* block)
{
    if (block != 0)
    {
        ((stdlib_block_t*)block - 1)->used = 0;
    }
}

void* calloc(size_t count, size_t size)
{
    if (size != 0 && count > SYSCALL_HEAP_MAX / size)
    {
        return 0;
    }

    void* block = malloc(count * size);

    if (block != 0)
    {
        memset(block, 0, count * size);
    }

    return block;
}

void* realloc(void* block, size_t size)
{
    if (block == 0)
    {
        return malloc(size);
    }

    if (size == 0)
    {
        free(block);
        return 0;
    }

    size_t old = ((stdlib_block_t*)block - 1)->size;

    if (size <= old)
    {
        return block;
    }

    void* moved = malloc(size);

    if (moved != 0)
    {
        memcpy(moved, block, old);
        free(block);
    }

    return moved;
}

void exit(int code)
{
    sys_exit(code);
}

int atoi(const char* text)
{
    uint32_t value = 0;
    int negative;

    while (*text == ' ' || *text == '\t')
    {
        ++text;
    }

    negative = *text == '-';

    if (*text == '-' || *text == '+')
    {
        ++text;
    }

    for (; *text >= '0' && *text <= '9'; ++text)
    {
        value = value * 10 + (uint32_t)(*text - '0');
    }

    return (int)(negative ? 0u - value : value);
}
