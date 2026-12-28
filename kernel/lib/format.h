#ifndef FORMAT_H
#define FORMAT_H

/*
 * printf formatting, shared by the kernel log and the programs' C
 * library. Supported conversions:
 *   %c %s %d %i %u %x %X %p %%
 *   %llx / %llX   64-bit hex
 *   width, '-' and '0' flags, e.g. %08x, %4u, %-10s
 */

#include <stdarg.h>

typedef void (*format_put_t)(char character, void* context);

/* Formats into `put`, one character at a time. */
void format_write(format_put_t put, void* context, const char* format, va_list arguments);

#endif
