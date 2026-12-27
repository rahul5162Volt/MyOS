#ifndef PAGING_H
#define PAGING_H

#include <stdint.h>

/*
 * 32-bit paging with 4 KiB pages (no PAE). See vm_layout.h for the
 * address layout: the kernel runs in the top 1 GiB, physical memory
 * below 768 MiB is direct-mapped at 0xC0000000, and the lower 3 GiB
 * are left for user programs (unmapped for now).
 */

#define PAGE_PRESENT       0x001
#define PAGE_WRITABLE      0x002
#define PAGE_USER          0x004
#define PAGE_WRITE_THROUGH 0x008
#define PAGE_CACHE_DISABLE 0x010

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
int paging_map_page(uint32_t virtual_address, uint32_t physical_address, uint32_t flags);

/*
 * Maps every page of [virtual_address, + size) to the matching
 * physical pages. Both addresses must have the same page offset.
 */
int paging_map_range(uint32_t virtual_address, uint32_t physical_address,
                     uint32_t size, uint32_t flags);

/*
 * Maps device memory (such as the framebuffer) into the kernel's
 * device window and returns the kernel pointer for physical_address,
 * or 0 if the window is full.
 */
void* paging_map_device(uint32_t physical_address, uint32_t size, uint32_t flags);

/* Physical address of the kernel page directory (the CR3 value). */
uint32_t paging_get_directory_physical(void);

void paging_unmap_page(uint32_t virtual_address);

/*
 * Looks up a virtual address. Returns 1 and writes the physical
 * address if it is mapped, 0 if not.
 */
int paging_translate(uint32_t virtual_address, uint32_t* physical_address);

int paging_is_enabled(void);

#endif
