#ifndef KERNEL_TEST_H
#define KERNEL_TEST_H

#include <stdint.h>

typedef void (*kernel_test_progress_t)(uint32_t done, uint32_t total);

/*
 * Runs every test, reporting each one to `progress`, and logs the
 * results to the serial port. Returns the number that failed.
 */
uint32_t kernel_test_run(kernel_test_progress_t progress);

/* The diagnostics pages, until Esc. */
void kernel_test_show(void);

#endif
