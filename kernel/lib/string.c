#include "string.h"

#include <stdint.h>

void* memcpy(void* destination, const void* source, size_t count)
{
    uint8_t* d = (uint8_t*)destination;
    const uint8_t* s = (const uint8_t*)source;

    /*
     * rep movsb is simple and fast enough on every x86 CPU we target,
     * and GCC cannot turn it back into a recursive memcpy call.
     */
    __asm__ volatile("rep movsb" : "+D"(d), "+S"(s), "+c"(count) : : "memory");

    return destination;
}

void* memmove(void* destination, const void* source, size_t count)
{
    uint8_t* d = (uint8_t*)destination;
    const uint8_t* s = (const uint8_t*)source;

    if (d == s || count == 0)
    {
        return destination;
    }

    if (d < s || d >= s + count)
    {
        return memcpy(destination, source, count);
    }

    /*
     * Overlapping with destination after source: copy backwards.
     */
    d += count - 1;
    s += count - 1;

    __asm__ volatile("std\n\t"
                     "rep movsb\n\t"
                     "cld"
                     : "+D"(d), "+S"(s), "+c"(count)
                     :
                     : "memory");

    return destination;
}

void* memset(void* destination, int value, size_t count)
{
    uint8_t* d = (uint8_t*)destination;

    __asm__ volatile("rep stosb" : "+D"(d), "+c"(count) : "a"((uint8_t)value) : "memory");

    return destination;
}

int memcmp(const void* first, const void* second, size_t count)
{
    const uint8_t* a = (const uint8_t*)first;
    const uint8_t* b = (const uint8_t*)second;

    for (size_t i = 0; i < count; ++i)
    {
        if (a[i] != b[i])
        {
            return a[i] < b[i] ? -1 : 1;
        }
    }

    return 0;
}

size_t strlen(const char* text)
{
    size_t length = 0;

    while (text[length] != '\0')
    {
        ++length;
    }

    return length;
}

int strcmp(const char* first, const char* second)
{
    return strncmp(first, second, SIZE_MAX);
}

int strncmp(const char* first, const char* second, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        uint8_t a = (uint8_t)first[i];
        uint8_t b = (uint8_t)second[i];

        if (a != b)
        {
            return a < b ? -1 : 1;
        }

        if (a == '\0')
        {
            break;
        }
    }

    return 0;
}

char* strchr(const char* text, int character)
{
    for (;; ++text)
    {
        if (*text == (char)character)
        {
            return (char*)text;
        }

        if (*text == '\0')
        {
            return 0;
        }
    }
}

char* strrchr(const char* text, int character)
{
    char* last = 0;

    for (;; ++text)
    {
        if (*text == (char)character)
        {
            last = (char*)text;
        }

        if (*text == '\0')
        {
            return last;
        }
    }
}

size_t strlcpy(char* destination, const char* source, size_t size)
{
    size_t length = strlen(source);

    if (size != 0)
    {
        size_t copied = length < size ? length : size - 1;

        memcpy(destination, source, copied);
        destination[copied] = '\0';
    }

    return length;
}
