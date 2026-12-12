#ifndef PAGING_H
#define PAGING_H

#include <stdint.h>

/*
 * 32-bit paging with 4 KiB pages (no PAE).
 *
 * The kernel address space identity-maps all usable RAM, so a physical
 * address and its kernel virtual address are the same. Page 0 is left
 * unmapped so null-pointer dereferences fault instead of reading the
 * real-mode interrupt table.
 */

#define PAGE_PRESENT       0x001
#define PAGE_WRITABLE      0x002
#define PAGE_USER          0x004
#define PAGE_WRITE_THROUGH 0x008
#define PAGE_CACHE_DISABLE 0x010

/*
 * Builds the kernel page directory, identity-maps [0x1000, ram_end)
 * and turns paging on (CR0.PG, with CR0.WP so the kernel also honours
 * read-only pages). Returns 0 on failure (out of physical pages).
 */
int paging_initialize(uint64_t ram_end);

/*
 * Maps one 4 KiB page. Allocates a page table if needed.
 * Returns 0 if out of memory or if virtual/physical aren't aligned.
 */
int paging_map_page(uint32_t virtual_address, uint32_t physical_address, uint32_t flags);

/* Identity-maps every page that overlaps [base, base + size). */
int paging_identity_map_range(uint32_t base, uint32_t size, uint32_t flags);

void paging_unmap_page(uint32_t virtual_address);

/*
 * Looks up a virtual address. Returns 1 and writes the physical
 * address if it is mapped, 0 if not.
 */
int paging_translate(uint32_t virtual_address, uint32_t* physical_address);

int paging_is_enabled(void);

#endif
