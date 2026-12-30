#ifndef VM_LAYOUT_H
#define VM_LAYOUT_H

#include <stdint.h>

/*
 * Kernel virtual address layout (higher-half kernel).
 *
 *   0x00000000 - 0xBFFFFFFF  user space (3 GiB), unmapped for now,
 *                            so null and stray low pointers fault
 *   0xC0000000 - 0xEFFFFFFF  direct map of physical 0 - 768 MiB
 *                            (the kernel image lives here, linked
 *                            at 0xC0010000 = physical 0x10000)
 *   0xF0000000 - 0xF7FFFFFF  kernel heap (128 MiB, fixed)
 *   0xF8000000 - 0xFFBFFFFF  device memory window (framebuffer, ...)
 *   0xFFC00000 - 0xFFFFFFFF  unused (kept free)
 *
 * Keep KERNEL_VIRTUAL_BASE in sync with kernel_entry.asm and
 * linker.ld in this folder.
 */

/* The lowest address of the kernel's half. */
#define KERNEL_SPACE_START 0xC0000000u

#define KERNEL_VIRTUAL_BASE 0xC0000000u

#define KERNEL_DIRECT_MAP_SIZE 0x30000000u /* 768 MiB */
#define KERNEL_DIRECT_MAP_END  (KERNEL_VIRTUAL_BASE + KERNEL_DIRECT_MAP_SIZE)

/* Physical memory below this is reachable through the direct map. */
#define KERNEL_DIRECT_MAP_PHYSICAL_LIMIT ((uint64_t)KERNEL_DIRECT_MAP_SIZE)

#define KERNEL_HEAP_BASE 0xF0000000u
#define KERNEL_HEAP_SIZE 0x08000000u /* 128 MiB */

#define KERNEL_MMIO_BASE 0xF8000000u
#define KERNEL_MMIO_END  0xFFC00000u

#define USER_SPACE_END KERNEL_VIRTUAL_BASE

/* Where a program's memory ends. */
#define PROGRAM_SPACE_END USER_SPACE_END

/* No 64-bit programs here. */
#define ARCH_RUNS_64BIT_PROGRAMS 0
#define PROGRAM_STACK_TOP_WIDE   0

/* Physical address -> kernel pointer (only below the direct-map limit). */
#define PHYS_TO_VIRT(physical) ((void*)((uintptr_t)(physical) + KERNEL_VIRTUAL_BASE))

/* Direct-map kernel pointer -> physical address. */
#define VIRT_TO_PHYS(virtual) ((uint32_t)(uintptr_t)(virtual) - KERNEL_VIRTUAL_BASE)

#endif
