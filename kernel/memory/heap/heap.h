#ifndef MEMORY_HEAP_H
#define MEMORY_HEAP_H

#include <stdint.h>

void* memory_allocate(uint32_t size);
void memory_free(void* address);

#endif
