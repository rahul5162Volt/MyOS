#include "memory_bitmap.h"

#include "string.h"

static uint8_t* memory_used_bitmap;
static uint8_t* memory_reserved_bitmap;
static uint32_t memory_page_count;

static uint32_t memory_bitmap_bytes(uint32_t page_count)
{
    return (page_count + 7) / 8;
}

static int memory_bitmap_page_valid(uint32_t page)
{
    return memory_used_bitmap != 0 && page < memory_page_count;
}

uint32_t memory_bitmap_storage_size(uint32_t page_count)
{
    return 2 * memory_bitmap_bytes(page_count);
}

void memory_bitmap_initialize(void* storage, uint32_t page_count)
{
    uint32_t bytes = memory_bitmap_bytes(page_count);

    memory_used_bitmap = (uint8_t*)storage;
    memory_reserved_bitmap = (uint8_t*)storage + bytes;
    memory_page_count = page_count;

    memset(memory_used_bitmap, 0xFF, bytes);
    memset(memory_reserved_bitmap, 0x00, bytes);
}

uint32_t memory_bitmap_page_count(void)
{
    return memory_page_count;
}

void memory_bitmap_mark_used(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return;
    }

    memory_used_bitmap[page / 8] |= (uint8_t)(1u << (page % 8));
}

void memory_bitmap_mark_free(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return;
    }

    memory_used_bitmap[page / 8] &= (uint8_t) ~(1u << (page % 8));
}

void memory_bitmap_mark_reserved(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return;
    }

    memory_reserved_bitmap[page / 8] |= (uint8_t)(1u << (page % 8));
}

int memory_bitmap_is_used(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return 1;
    }

    return (memory_used_bitmap[page / 8] & (1u << (page % 8))) != 0;
}

int memory_bitmap_is_reserved(uint32_t page)
{
    if (!memory_bitmap_page_valid(page))
    {
        return 1;
    }

    return (memory_reserved_bitmap[page / 8] & (1u << (page % 8))) != 0;
}
