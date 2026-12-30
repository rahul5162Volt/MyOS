#ifndef VM_LAYOUT_H
#define VM_LAYOUT_H

#include <stdint.h>

/*
 * Kernel virtual address layout, four-level paging.
 *
 *   0x0000000000000000 - 0x00007FFFFFFFFFFF  user space, programs
 *   0xFFFF800000000000 - +4 GiB              direct map of physical memory
 *   0xFFFFC00000000000 - +128 MiB            kernel heap
 *   0xFFFFD00000000000 - +1 GiB              device memory window
 *   0xFFFFFFFF80000000 - +2 MiB              the kernel image, linked at
 *                                            +0x10000 = physical 0x10000
 *
 * Keep KERNEL_VIRTUAL_BASE and KERNEL_DIRECT_MAP_BASE in sync with
 * kernel_entry.asm and linker.ld in this folder.
 */

#define KERNEL_VIRTUAL_BASE    0xFFFFFFFF80000000ull
#define KERNEL_DIRECT_MAP_BASE 0xFFFF800000000000ull

#define KERNEL_DIRECT_MAP_SIZE 0x100000000ull /* 4 GiB */
#define KERNEL_DIRECT_MAP_END  (KERNEL_DIRECT_MAP_BASE + KERNEL_DIRECT_MAP_SIZE)

#define KERNEL_DIRECT_MAP_PHYSICAL_LIMIT KERNEL_DIRECT_MAP_SIZE

#define KERNEL_HEAP_BASE 0xFFFFC00000000000ull
#define KERNEL_HEAP_SIZE 0x08000000u /* 128 MiB */

#define KERNEL_MMIO_BASE 0xFFFFD00000000000ull
#define KERNEL_MMIO_END  (KERNEL_MMIO_BASE + 0x40000000ull)

#define USER_SPACE_END 0x0000800000000000ull

/* Where a program's memory ends: a 64-bit one has the whole lower half. */
#define PROGRAM_SPACE_END USER_SPACE_END

/*
 * 64-bit programs run here. Their stack is far above 4 GiB, so that an
 * address cut to 32 bits anywhere shows at once. An unmapped page is above.
 */
#define ARCH_RUNS_64BIT_PROGRAMS 1
#define PROGRAM_STACK_TOP_WIDE   0x00007FFFFFFFE000ull

/* The lowest address of the kernel's half. */
#define KERNEL_SPACE_START KERNEL_DIRECT_MAP_BASE

/* Physical address -> kernel pointer (only below the direct-map limit). */
#define PHYS_TO_VIRT(physical) ((void*)((uintptr_t)(physical) + KERNEL_DIRECT_MAP_BASE))

/* A pointer into the kernel image or the direct map -> physical address. */
static inline uintptr_t vm_physical(uintptr_t address)
{
    return address -
           (address >= KERNEL_VIRTUAL_BASE ? KERNEL_VIRTUAL_BASE : KERNEL_DIRECT_MAP_BASE);
}

#define VIRT_TO_PHYS(virtual) vm_physical((uintptr_t)(virtual))

#endif
