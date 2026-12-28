#ifndef KERNEL_TEST_DISPLAY_H
#define KERNEL_TEST_DISPLAY_H

/* One program owns the screen (the display server's part of the kernel). */

int test_screen_one_holder(void);
int test_paging_shared_page(void);
int test_display_program(void);
int test_display_memory_refused(void);
int test_display_windows(void);
int test_display_mouse_refused(void);
int test_display_apps(void);

#endif
