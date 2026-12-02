#include "memory.h"
#include "memory_bitmap.h"
#include "memory_region.h"

extern unsigned char kernel_end;

#define MEMORY_REGION_USABLE 1

#define MEMORY_PROTECTED_END 0x00100000

#define MEMORY_HEAP_START 0x00100000
#define MEMORY_HEAP_SIZE  0x00100000

static uintptr_t memory_align_up(uintptr_t address)
{
    return (address + MEMORY_PAGE_SIZE - 1) &
           ~(MEMORY_PAGE_SIZE - 1);
}

void memory_initialize(
    const memory_region_t* regions,
    uint32_t region_count
)
{
    /*
     * Start with every physical page reserved.
     */
    memory_bitmap_initialize();

    if (regions == 0 || region_count == 0)
    {
        return;
    }

    /*
     * Mark BIOS-reported usable memory as free.
     */
    for (uint32_t i = 0; i < region_count; ++i)
    {
        const memory_region_t* region = &regions[i];

        if (region->length == 0)
        {
            continue;
        }

        if (region->type == MEMORY_REGION_USABLE)
        {
            memory_mark_region_free(
                region->base,
                region->length
            );
        }
        else
        {
            memory_reserve_region(
                region->base,
                region->length
            );
        }
    }

    /*
     * Never allocate the first 1 MiB.
     */
    memory_reserve_region(
        0,
        MEMORY_PROTECTED_END
    );

    /*
     * Reserve everything through the end of the kernel.
     */
    uintptr_t kernel_end_address =
        memory_align_up((uintptr_t)&kernel_end);

    memory_reserve_region(
        0,
        kernel_end_address
    );

    /*
    * Reserve the protected-mode kernel stack.
    *
    * The stack starts at 0x90000 and grows downward,
    * so reserve the page immediately below it as well.
    */
    memory_reserve_region(
        0x8F000,
        0x2000
    );

    /*
    * Reserve the initial kernel heap region.
    */
    memory_reserve_region(
        MEMORY_HEAP_START,
        MEMORY_HEAP_SIZE
    );
}
