#ifndef KERNEL_PANIC_H
#define KERNEL_PANIC_H

/*
 * Stops the kernel: logs the reason to serial, shows it on screen
 * (if the framebuffer is up) and halts with interrupts disabled.
 */
void kernel_panic(const char* reason) __attribute__((noreturn));

#endif
