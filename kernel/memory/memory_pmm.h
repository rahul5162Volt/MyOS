#ifndef MEMORY_PMM_H
#define MEMORY_PMM_H

#include <stdint.h>

void* memory_allocate_page(void);
void memory_free_page(void* address);

int memory_is_page_available(void* address);

#endif
