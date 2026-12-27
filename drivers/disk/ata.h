#ifndef ATA_H
#define ATA_H

/*
 * ATA (IDE) disks on the primary channel, in PIO mode with 28-bit LBA.
 * Transfers are polled; the disk's interrupt is switched off.
 */

/*
 * Looks for a master and a slave disk and registers each one found as
 * block device "ata0" or "ata1". Needs the scheduler (it uses a mutex).
 */
void ata_initialize(void);

#endif
