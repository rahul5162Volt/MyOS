#ifndef PIT_H
#define PIT_H

#include <stdint.h>

void pit_initialize(uint32_t frequency);

/*
 * Busy-waits on channel 2, which needs no interrupts. At most 54 ms.
 * Returns 0 if the channel never finished.
 */
int pit_wait_ms(uint32_t milliseconds);

#endif
