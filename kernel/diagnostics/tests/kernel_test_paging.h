#ifndef KERNEL_TEST_PAGING_H
#define KERNEL_TEST_PAGING_H

int test_paging_enabled(void);
int test_paging_higher_half(void);
int test_paging_direct_map(void);
int test_paging_lower_half_unmapped(void);
int test_paging_map_unmap(void);

#endif
