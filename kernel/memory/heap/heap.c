#include "heap.h"

#include "kernel_panic.h"
#include "memory.h"
#include "paging.h"
#include "string.h"
#include "cpu/cpu.h"

#define HEAP_MAGIC_USED 0xA110CA7Eu
#define HEAP_MAGIC_FREE 0xF4EEB10Cu

/* Never split off a free block smaller than this payload. */
#define HEAP_MIN_SPLIT 16

typedef struct heap_block
{
    uint32_t magic;            /* HEAP_MAGIC_USED or HEAP_MAGIC_FREE */
    uint32_t size;             /* payload bytes after this header    */
    struct heap_block* previous;
    struct heap_block* next;
} heap_block_t;

_Static_assert(sizeof(heap_block_t) == HEAP_ALIGNMENT,
               "heap header must keep payloads 16-byte aligned");

static uint32_t heap_start;
static uint32_t heap_end;        /* end of mapped memory */
static uint32_t heap_limit_end;  /* heap may not grow past this */

static heap_block_t* heap_first;
static heap_block_t* heap_last;

static uint32_t heap_align(uint32_t size)
{
    return (size + HEAP_ALIGNMENT - 1) & ~(uint32_t)(HEAP_ALIGNMENT - 1);
}

static uint8_t* heap_payload(heap_block_t* block)
{
    return (uint8_t*)(block + 1);
}

static heap_block_t* heap_block_from_payload(void* pointer)
{
    return (heap_block_t*)pointer - 1;
}

static uint32_t heap_block_end(heap_block_t* block)
{
    return (uint32_t)(uintptr_t)heap_payload(block) + block->size;
}

/*
 * Maps more pages at the end of the heap so that at least `bytes`
 * more bytes are available. Returns 0 if out of room or memory.
 */
static int heap_grow(uint32_t bytes)
{
    uint32_t new_end =
        (heap_end + bytes + MEMORY_PAGE_SIZE - 1) &
        ~(uint32_t)(MEMORY_PAGE_SIZE - 1);

    if (new_end < heap_end || new_end > heap_limit_end)
    {
        return 0;
    }

    for (uint32_t address = heap_end; address < new_end;
         address += MEMORY_PAGE_SIZE)
    {
        void* page = memory_allocate_page();

        if (page == 0 ||
            !paging_map_page(address, (uint32_t)(uintptr_t)page,
                             PAGE_WRITABLE))
        {
            /* Give back what this call mapped. */
            if (page != 0)
            {
                memory_free_page(page);
            }

            for (uint32_t undo = heap_end; undo < address;
                 undo += MEMORY_PAGE_SIZE)
            {
                uint32_t physical;

                if (paging_translate(undo, &physical))
                {
                    paging_unmap_page(undo);
                    memory_free_page((void*)(uintptr_t)physical);
                }
            }

            return 0;
        }
    }

    uint32_t old_end = heap_end;
    heap_end = new_end;

    /* Extend a trailing free block, or append a new one. */
    if (heap_last != 0 && heap_last->magic == HEAP_MAGIC_FREE)
    {
        heap_last->size += new_end - old_end;
    }
    else
    {
        heap_block_t* block = (heap_block_t*)(uintptr_t)old_end;

        block->magic = HEAP_MAGIC_FREE;
        block->size = new_end - old_end - sizeof(heap_block_t);
        block->previous = heap_last;
        block->next = 0;

        if (heap_last != 0)
        {
            heap_last->next = block;
        }
        else
        {
            heap_first = block;
        }

        heap_last = block;
    }

    return 1;
}

/* Splits `block` so it keeps `size` bytes; the rest becomes a free block. */
static void heap_split(heap_block_t* block, uint32_t size)
{
    if (block->size < size + sizeof(heap_block_t) + HEAP_MIN_SPLIT)
    {
        return;
    }

    heap_block_t* rest =
        (heap_block_t*)(uintptr_t)((uint32_t)(uintptr_t)heap_payload(block) + size);

    rest->magic = HEAP_MAGIC_FREE;
    rest->size = block->size - size - sizeof(heap_block_t);
    rest->previous = block;
    rest->next = block->next;

    if (block->next != 0)
    {
        block->next->previous = rest;
    }
    else
    {
        heap_last = rest;
    }

    block->next = rest;
    block->size = size;
}

/* Absorbs block->next into block. Both must be free. */
static void heap_merge_with_next(heap_block_t* block)
{
    heap_block_t* next = block->next;

    block->size += sizeof(heap_block_t) + next->size;
    block->next = next->next;

    if (next->next != 0)
    {
        next->next->previous = block;
    }
    else
    {
        heap_last = block;
    }

    next->magic = 0;
}

int heap_initialize(uint32_t start, uint32_t limit)
{
    if ((start % MEMORY_PAGE_SIZE) != 0 || limit < MEMORY_PAGE_SIZE ||
        start + limit < start)
    {
        return 0;
    }

    heap_start = start;
    heap_end = start;
    heap_limit_end = start + limit;
    heap_first = 0;
    heap_last = 0;

    return 1;
}

static void* heap_malloc_unlocked(size_t size)
{
    if (size == 0 || size > heap_limit_end - heap_start)
    {
        return 0;
    }

    uint32_t needed = heap_align((uint32_t)size);

    while (1)
    {
        for (heap_block_t* block = heap_first; block != 0; block = block->next)
        {
            if (block->magic == HEAP_MAGIC_FREE && block->size >= needed)
            {
                heap_split(block, needed);
                block->magic = HEAP_MAGIC_USED;

                return heap_payload(block);
            }
        }

        /*
         * No fit: grow. If the last block is free it already covers
         * part of the request, but asking for the full amount plus a
         * header is simple and always enough.
         */
        if (!heap_grow(needed + sizeof(heap_block_t)))
        {
            return 0;
        }
    }
}

void* kcalloc(size_t count, size_t size)
{
    if (count != 0 && size > (size_t)-1 / count)
    {
        return 0;
    }

    void* pointer = kmalloc(count * size);

    if (pointer != 0)
    {
        memset(pointer, 0, count * size);
    }

    return pointer;
}

static heap_block_t* heap_validate_pointer(void* pointer, const char* caller)
{
    uint32_t address = (uint32_t)(uintptr_t)pointer;

    if (address < heap_start + sizeof(heap_block_t) ||
        address >= heap_end ||
        (address % HEAP_ALIGNMENT) != 0)
    {
        (void)caller;
        kernel_panic("heap: pointer is not from kmalloc");
    }

    heap_block_t* block = heap_block_from_payload(pointer);

    if (block->magic == HEAP_MAGIC_FREE)
    {
        kernel_panic("heap: double free");
    }

    if (block->magic != HEAP_MAGIC_USED)
    {
        kernel_panic("heap: corrupted block header");
    }

    return block;
}

static void heap_free_unlocked(void* pointer)
{
    if (pointer == 0)
    {
        return;
    }

    heap_block_t* block = heap_validate_pointer(pointer, "kfree");

    block->magic = HEAP_MAGIC_FREE;

    if (block->next != 0 && block->next->magic == HEAP_MAGIC_FREE)
    {
        heap_merge_with_next(block);
    }

    if (block->previous != 0 && block->previous->magic == HEAP_MAGIC_FREE)
    {
        heap_merge_with_next(block->previous);
    }
}

static void* heap_realloc_unlocked(void* pointer, size_t size)
{
    if (pointer == 0)
    {
        return heap_malloc_unlocked(size);
    }

    if (size == 0)
    {
        heap_free_unlocked(pointer);
        return 0;
    }

    heap_block_t* block = heap_validate_pointer(pointer, "krealloc");
    uint32_t needed = heap_align((uint32_t)size);

    if (needed <= block->size)
    {
        heap_split(block, needed);

        /* The split-off tail may now touch a free neighbour. */
        heap_block_t* tail = block->next;

        if (tail != 0 && tail->magic == HEAP_MAGIC_FREE &&
            tail->next != 0 && tail->next->magic == HEAP_MAGIC_FREE)
        {
            heap_merge_with_next(tail);
        }

        return pointer;
    }

    /* Grow in place into a free neighbour when possible. */
    heap_block_t* next = block->next;

    if (next != 0 && next->magic == HEAP_MAGIC_FREE &&
        block->size + sizeof(heap_block_t) + next->size >= needed)
    {
        next->magic = HEAP_MAGIC_USED;
        heap_merge_with_next(block);
        heap_split(block, needed);
        return pointer;
    }

    void* moved = heap_malloc_unlocked(size);

    if (moved == 0)
    {
        return 0;
    }

    memcpy(moved, pointer, block->size);
    heap_free_unlocked(pointer);

    return moved;
}

static int heap_check_unlocked(void)
{
    heap_block_t* previous = 0;
    uint32_t expected_address = heap_start;

    for (heap_block_t* block = heap_first; block != 0; block = block->next)
    {
        if ((uint32_t)(uintptr_t)block != expected_address)
        {
            return 0;   /* gap or overlap between blocks */
        }

        if (block->magic != HEAP_MAGIC_USED && block->magic != HEAP_MAGIC_FREE)
        {
            return 0;   /* corrupted header */
        }

        if (block->previous != previous)
        {
            return 0;   /* broken back link */
        }

        if ((block->size % HEAP_ALIGNMENT) != 0 ||
            heap_block_end(block) > heap_end)
        {
            return 0;   /* bad size */
        }

        if (previous != 0 &&
            previous->magic == HEAP_MAGIC_FREE &&
            block->magic == HEAP_MAGIC_FREE)
        {
            return 0;   /* two adjacent free blocks: missed merge */
        }

        expected_address = heap_block_end(block);
        previous = block;
    }

    return previous == heap_last && expected_address == heap_end;
}

static void heap_get_stats_unlocked(heap_stats_t* stats)
{
    memset(stats, 0, sizeof(*stats));

    stats->heap_start = heap_start;
    stats->heap_size = heap_end - heap_start;
    stats->heap_limit = heap_limit_end - heap_start;

    for (heap_block_t* block = heap_first; block != 0; block = block->next)
    {
        if (block->magic == HEAP_MAGIC_USED)
        {
            stats->used_bytes += block->size;
            ++stats->used_blocks;
        }
        else
        {
            stats->free_bytes += block->size;
            ++stats->free_blocks;
        }
    }
}

/*
 * Public entry points. Threads can be preempted at any time, so each
 * heap operation runs with interrupts disabled (the single-CPU lock).
 */

void* kmalloc(size_t size)
{
    uint32_t flags = cpu_irq_save();
    void* pointer = heap_malloc_unlocked(size);
    cpu_irq_restore(flags);

    return pointer;
}

void kfree(void* pointer)
{
    uint32_t flags = cpu_irq_save();
    heap_free_unlocked(pointer);
    cpu_irq_restore(flags);
}

void* krealloc(void* pointer, size_t size)
{
    uint32_t flags = cpu_irq_save();
    void* result = heap_realloc_unlocked(pointer, size);
    cpu_irq_restore(flags);

    return result;
}

int heap_check(void)
{
    uint32_t flags = cpu_irq_save();
    int result = heap_check_unlocked();
    cpu_irq_restore(flags);

    return result;
}

void heap_get_stats(heap_stats_t* stats)
{
    uint32_t flags = cpu_irq_save();
    heap_get_stats_unlocked(stats);
    cpu_irq_restore(flags);
}
