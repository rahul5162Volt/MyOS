#ifndef AHCI_H
#define AHCI_H

/*
 * SATA disks on an AHCI controller, with DMA and 48-bit LBA. Found by
 * the PCI scan; transfers are polled.
 */

#include <stdint.h>

#include "block.h"

#define AHCI_CMD_READ_DMA  0x25 /* READ DMA EXT */
#define AHCI_CMD_WRITE_DMA 0x35 /* WRITE DMA EXT */
#define AHCI_CMD_FLUSH     0xEA /* FLUSH CACHE EXT */
#define AHCI_CMD_IDENTIFY  0xEC

/* One command moves at most this many pages (64 KiB). */
#define AHCI_PAGES            16
#define AHCI_SECTORS_PER_PAGE (4096 / BLOCK_SECTOR_SIZE)
#define AHCI_MAX_PER_COMMAND  (AHCI_PAGES * AHCI_SECTORS_PER_PAGE)

/* A piece of memory the disk reads or writes. */
typedef struct
{
    uint32_t address; /* physical */
    uint32_t address_high;
    uint32_t reserved;
    uint32_t size; /* bytes - 1 */
} ahci_region_t;

/* What the controller reads to run one command. */
typedef struct
{
    uint8_t fis[64]; /* the registers sent to the disk */
    uint8_t atapi[16];
    uint8_t reserved[48];
    ahci_region_t regions[AHCI_PAGES];
} ahci_table_t;

/*
 * Fills `table` for `command` on `count` sectors at `lba`, moving them
 * to or from the physical `pages`. Returns how many regions it used.
 */
uint32_t ahci_build_command(ahci_table_t* table, uint8_t command, uint32_t lba, uint32_t count,
                            const uint32_t* pages);

/*
 * Starts every AHCI controller and registers its disks as block devices
 * "sata0", "sata1", ... Needs PCI, paging and the scheduler.
 */
void ahci_initialize(void);

/* How many disks were registered, and the first of them or 0. */
uint32_t ahci_disk_count(void);
block_device_t* ahci_first_disk(void);

#endif
