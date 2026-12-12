#ifndef GDT_H
#define GDT_H

#include <stdint.h>

/*
 * Kernel-owned Global Descriptor Table.
 *
 * Replaces the temporary GDT that Stage 2 builds at 0x8000, so the
 * kernel no longer depends on bootloader memory staying intact, and
 * adds the user segments and TSS needed for ring 3 later.
 */

#define GDT_KERNEL_CODE_SELECTOR 0x08
#define GDT_KERNEL_DATA_SELECTOR 0x10
#define GDT_USER_CODE_SELECTOR   (0x18 | 3)
#define GDT_USER_DATA_SELECTOR   (0x20 | 3)
#define GDT_TSS_SELECTOR         0x28

void gdt_initialize(uint32_t kernel_stack_top);

/*
 * Stack the CPU switches to when an interrupt arrives in ring 3.
 * The scheduler will update this on every task switch.
 */
void gdt_set_kernel_stack(uint32_t kernel_stack_top);

#endif
