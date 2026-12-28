#ifndef USER_STDIO_H
#define USER_STDIO_H

/*
 * Program output. Nothing is held back: each call has written its text
 * when it returns, in pieces of at most SYSCALL_WRITE_MAX bytes, so
 * output up to that length stays in one piece. See format.h for the
 * conversions.
 */

#include <stdarg.h>
#include <stddef.h>

int printf(const char* format, ...) __attribute__((format(printf, 1, 2)));

/* Like printf into memory: always ends the text; returns its full length. */
int snprintf(char* buffer, size_t size, const char* format, ...)
    __attribute__((format(printf, 3, 4)));
int vsnprintf(char* buffer, size_t size, const char* format, va_list arguments);

int putchar(int character);
int puts(const char* text); /* adds a newline */

#endif
