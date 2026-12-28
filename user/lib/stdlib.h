#ifndef USER_STDLIB_H
#define USER_STDLIB_H

/*
 * Program memory and odds and ends. The heap grows as needed, up to
 * SYSCALL_HEAP_MAX; it is for one thread, which is all a program has.
 */

#include <stddef.h>

void* malloc(size_t size); /* 8-byte aligned; 0 if size is 0 or there is no memory */
void* calloc(size_t count, size_t size);
void* realloc(void* block, size_t size);
void free(void* block);

void exit(int code) __attribute__((noreturn));
int atoi(const char* text);

#endif
