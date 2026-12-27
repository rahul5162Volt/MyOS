#ifndef KERNEL_STRING_H
#define KERNEL_STRING_H

#include <stddef.h>

/*
 * Freestanding C library basics.
 *
 * GCC may emit calls to memcpy, memset, memmove and memcmp even with
 * -ffreestanding (struct copies, array initialisation), so the kernel
 * must provide them.
 */

void* memcpy(void* destination, const void* source, size_t count);
void* memmove(void* destination, const void* source, size_t count);
void* memset(void* destination, int value, size_t count);
int memcmp(const void* first, const void* second, size_t count);

size_t strlen(const char* text);

#endif
