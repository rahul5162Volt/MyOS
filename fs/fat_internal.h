#ifndef FAT_INTERNAL_H
#define FAT_INTERNAL_H

/* What the two halves of the FAT driver share: sectors and cluster chains. */

#include "fat.h"

#define FAT_FIRST_CLUSTER 2
#define FAT_CHAIN_END     0xFFFFFFFF

/* FAT numbers are little-endian and often unaligned. */
uint32_t fat_get16(const uint8_t* bytes);
uint32_t fat_get32(const uint8_t* bytes);

/* Returns 1 with the sector in `sector->data`. */
int fat_load_sector(const fat_volume_t* volume, fat_sector_t* sector, uint32_t lba);

int fat_cluster_valid(const fat_volume_t* volume, uint32_t cluster);
uint32_t fat_cluster_lba(const fat_volume_t* volume, uint32_t cluster);

/*
 * The cluster after `cluster`, or FAT_CHAIN_END. Returns 0 if the table
 * can't be read or points outside the volume.
 */
int fat_next_cluster(const fat_volume_t* volume, fat_sector_t* sector, uint32_t cluster,
                     uint32_t* next);

#endif
