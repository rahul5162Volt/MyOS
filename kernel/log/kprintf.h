#ifndef KPRINTF_H
#define KPRINTF_H

#include <stdarg.h>

/*
 * Kernel log output (currently the COM1 serial port).
 *
 * Supported conversions:
 *   %c %s %d %i %u %x %X %p %%
 *   %llx / %llX   64-bit hex (for physical addresses and E820 entries)
 *   width and '0' flag, e.g. %08x, %4u, %-10s
 */

void kprintf(const char* format, ...)
    __attribute__((format(printf, 1, 2)));

void kvprintf(const char* format, va_list arguments);

#endif
