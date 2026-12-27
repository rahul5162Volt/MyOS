#ifndef KERNEL_TEST_CLOCK_H
#define KERNEL_TEST_CLOCK_H

/* Register values (BCD, binary, 12-hour) become the right date and time. */
int test_clock_decode(void);

/* The real clock can be read and moves forward. */
int test_clock_ticks(void);

#endif
