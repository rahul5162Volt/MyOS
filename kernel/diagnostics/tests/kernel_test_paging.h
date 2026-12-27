#ifndef KERNEL_TEST_PAGING_H
#define KERNEL_TEST_PAGING_H

int test_paging_enabled(void);
int test_paging_identity_map(void);
int test_paging_null_page_unmapped(void);
int test_paging_map_unmap(void);

#endif
