#ifndef PAGING_H
#define PAGING_H

#include <stdint.h>

/*
 * Pages of 4 KiB. kernel/arch/ implements this; its vm_layout.h has the
 * address layout.
 */

#define PAGE_PRESENT       0x001
#define PAGE_WRITABLE      0x002
#define PAGE_USER          0x004
#define PAGE_WRITE_THROUGH 0x008
#define PAGE_CACHE_DISABLE 0x010
/*
 * A bit the CPU ignores: the frame is not the address space's own (the
 * screen), so it isn't freed with it and system calls don't touch it.
 */
#define PAGE_SHARED 0x200

/*
 * Builds the kernel page directory: page tables for the whole kernel
 * half, and the direct map of [0, min(ram_end, 768 MiB)). Switches
 * CR3 to it (dropping the boot identity map) and sets CR0.WP so the
 * kernel also honours read-only pages. Returns 0 if out of memory.
 */
int paging_initialize(uint64_t ram_end);

/*
 * Maps one 4 KiB page. Allocates a page table if needed.
 * Returns 0 if out of memory or if virtual/physical aren't aligned.
 */
int paging_map_page(uintptr_t virtual_address, uintptr_t physical_address, uint32_t flags);

/*
 * Maps every page of [virtual_address, + size) to the matching
 * physical pages. Both addresses must have the same page offset.
 */
int paging_map_range(uintptr_t virtual_address, uintptr_t physical_address, uint32_t size,
                     uint32_t flags);

/*
 * Maps device memory (such as the framebuffer) into the kernel's
 * device window and returns the kernel pointer for physical_address,
 * or 0 if the window is full.
 */
void* paging_map_device(uintptr_t physical_address, uint32_t size, uint32_t flags);

/*
 * The same for registers that the firmware put anywhere below 1 TiB (a
 * 64-bit BAR). Above 4 GiB they are reached through one 4 MiB page
 * (PSE-36), so call it before the first address space is created.
 */
void* paging_map_device_above_4g(uint64_t physical_address, uint32_t size, uint32_t flags);

/* Physical address of the kernel page directory (the CR3 value). */
uintptr_t paging_get_directory_physical(void);

void paging_unmap_page(uintptr_t virtual_address);

/*
 * Looks up a virtual address. Returns 1 and writes the physical
 * address if it is mapped, 0 if not.
 */
int paging_translate(uintptr_t virtual_address, uintptr_t* physical_address);

int paging_is_enabled(void);

/*
 * Address spaces. Each one is a page directory whose kernel half
 * (0xC0000000 and up) is the same as the kernel's, and whose lower
 * 3 GiB belong to it alone. All functions take the physical address
 * of the directory. The functions above always work on the kernel
 * directory.
 */

/* New address space with an empty lower half. Returns 0 if out of memory. */
uintptr_t paging_create_address_space(void);

/*
 * Maps one user page (PAGE_USER is added). The address space owns the
 * physical page from then on, unless flags has PAGE_SHARED. Returns 0 if out of memory, if an
 * address isn't aligned, if virtual_address isn't below USER_SPACE_END, or if it is already mapped.
 */
int paging_map_user_page(uintptr_t directory, uintptr_t virtual_address, uintptr_t physical_address,
                         uint32_t flags);

/* paging_translate() for a lower-half address of one address space. */
int paging_translate_user(uintptr_t directory, uintptr_t virtual_address,
                          uintptr_t* physical_address);

/* Whether the address is mapped there and the program may write it. */
int paging_user_writable(uintptr_t directory, uintptr_t virtual_address);

/* Whether the address is mapped there with PAGE_SHARED. */
int paging_user_shared(uintptr_t directory, uintptr_t virtual_address);

/*
 * Frees every user page, every user page table and the directory. The
 * directory must not be the one loaded in CR3.
 */
void paging_destroy_address_space(uintptr_t directory);

/* Loads CR3, if it doesn't hold this directory already. */
void paging_switch_directory(uintptr_t directory);

#endif
