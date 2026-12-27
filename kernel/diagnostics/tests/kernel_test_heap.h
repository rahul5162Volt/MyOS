#ifndef KERNEL_TEST_HEAP_H
#define KERNEL_TEST_HEAP_H

int test_heap_allocation(void);
int test_heap_multiple_allocation(void);
int test_heap_allocation_sizes(void);
int test_heap_free_reuse(void);
int test_heap_coalescing(void);
int test_heap_realloc(void);
int test_heap_stress(void);
int test_heap_out_of_memory(void);

#endif
