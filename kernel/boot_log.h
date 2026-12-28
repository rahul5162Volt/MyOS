#ifndef BOOT_LOG_H
#define BOOT_LOG_H

/* The first log messages, the same on both kernels. */

/* Opens the serial port; prints the greeting, with `kind` after "MyOS", and the kernel image. */
void boot_log_start(const char* kind);

/* Which firmware booted, and its memory map. */
void boot_log_memory_map(void);

/* After the page allocator is set up. */
void boot_log_physical_memory(void);

#endif
