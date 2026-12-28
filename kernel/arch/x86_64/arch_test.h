#ifndef ARCH_TEST_H
#define ARCH_TEST_H

/* The diagnostics that know this processor's registers. */

/* frame_test.c: a made-up frame reads back through arch.h. */
int test_arch_frames(void);

/* arch_test.asm: every register survives interrupts. */
int arch_test_interrupt_registers(void);

#endif
