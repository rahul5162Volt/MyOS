#include "memory_bitmap.h"

#define MEMORY_MAX_PAGES 1048576
#define MEMORY_BITMAP_SIZE (MEMORY_MAX_PAGES / 8)

static unsigned char memory_bitmap[MEMORY_BITMAP_SIZE];
static unsigned char memory_reserved_bitmap[MEMORY_BITMAP_SIZE];

static int memory_bitmap_page_valid(uint32_t page)
{
    return page < MEMORY_MAX_PAGES;
}

void memory_bitmap_initialize(void)
{
    for (uint32_t i = 0; i < MEMORY_BITMAP_SIZE; ++i)
    {
        memory_bitmap[i] = 0xFF;
        memory_reserved_bitmap[i] = 0x00;
    }
}

void memory_bitmap_mark_used(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return;
    }

    memory_bitmap[page / 8] |=
        (unsigned char)(1u << (page % 8));
}

void memory_bitmap_mark_free(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return;
    }

    memory_bitmap[page / 8] &=
        (unsigned char)~(1u << (page % 8));
}

void memory_bitmap_mark_reserved(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return;
    }

    memory_reserved_bitmap[page / 8] |=
        (unsigned char)(1u << (page % 8));
}

int memory_bitmap_is_used(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return 0;
    }

    return
        (memory_bitmap[page / 8] &
         (unsigned char)(1u << (page % 8))) != 0;
}

int memory_bitmap_is_reserved(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return 0;
    }

    return
        (memory_reserved_bitmap[page / 8] &
         (unsigned char)(1u << (page % 8))) != 0;
}
