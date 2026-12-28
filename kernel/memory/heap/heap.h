#ifndef KERNEL_HEAP_H
#define KERNEL_HEAP_H

#include <stddef.h>
#include <stdint.h>

/*
 * Kernel heap: kmalloc / kfree.
 *
 * The heap lives in its own virtual address range just above the
 * identity-mapped RAM. It starts empty and grows on demand: each time
 * it needs more room it takes physical pages from the page allocator
 * and maps them at the end of the range.
 *
 * Blocks carry a header (16 bytes, 32 in the 64-bit kernel) and form one address-ordered list.
 * Allocation is first-fit with splitting; kfree merges a block with
 * free neighbours, so memory doesn't fragment into unusable pieces.
 * Every pointer returned is 16-byte aligned.
 */

#define HEAP_ALIGNMENT 16

typedef struct
{
    uintptr_t heap_start; /* first virtual address of the heap */
    uint32_t heap_size;   /* bytes currently mapped             */
    uint32_t heap_limit;  /* maximum bytes the heap may grow to */
    uint32_t used_bytes;  /* payload bytes in allocated blocks  */
    uint32_t free_bytes;  /* payload bytes in free blocks       */
    uint32_t used_blocks;
    uint32_t free_blocks;
} heap_stats_t;

/* Sets up an empty heap at [start, start + limit). Returns 0 on bad input. */
int heap_initialize(uintptr_t start, uint32_t limit);

void* kmalloc(size_t size);
void* kcalloc(size_t count, size_t size);
void* krealloc(void* pointer, size_t size);
void kfree(void* pointer);

/*
 * Walks every block and checks headers, links, sizes and that no two
 * free blocks are adjacent. Returns 1 if the heap is consistent.
 */
int heap_check(void);

void heap_get_stats(heap_stats_t* stats);

#endif
