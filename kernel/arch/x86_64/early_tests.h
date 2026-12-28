#ifndef EARLY_TESTS_H
#define EARLY_TESTS_H

#include <stdint.h>

/*
 * The checks the 64-bit kernel can run before it has interrupts. They
 * end with the "TESTS DONE:" line that tools/qemu-test.sh reads.
 */
void early_tests_run(uintptr_t framebuffer_physical, uint32_t framebuffer_size);

#endif
