#ifndef FAT_INTERNAL_H
#define FAT_INTERNAL_H

/* What the parts of the FAT driver share: sectors, cluster chains and directory slots. */

#include "fat.h"

#define FAT_FIRST_CLUSTER 2
#define FAT_CHAIN_END     0xFFFFFFFF

/* A 32-byte directory entry. */
#define ENTRY_SIZE         32
#define ENTRY_ATTRIBUTES   11
#define ENTRY_CASE         12
#define ENTRY_CLUSTER_HIGH 20
#define ENTRY_CLUSTER_LOW  26
#define ENTRY_FILE_SIZE    28
#define ENTRIES_PER_SECTOR (BLOCK_SECTOR_SIZE / ENTRY_SIZE)

#define ENTRY_END     0x00
#define ENTRY_DELETED 0xE5

#define ATTRIBUTE_READ_ONLY    0x01
#define ATTRIBUTE_VOLUME_LABEL 0x08
#define ATTRIBUTE_DIRECTORY    0x10
#define ATTRIBUTE_ARCHIVE      0x20
#define ATTRIBUTE_LONG_NAME    0x0F

#define CASE_LOWER_BASE      0x08
#define CASE_LOWER_EXTENSION 0x10

#define BASE_LENGTH      8
#define EXTENSION_LENGTH 3

/* A long name is spread over entries placed before the short one, last part first. */
#define LONG_LAST      0x40
#define LONG_CHECKSUM  13
#define LONG_CHARS     13
#define LONG_PARTS_MAX 20

/* Where the characters sit in a long-name entry. */
extern const uint8_t fat_long_offsets[LONG_CHARS];

/* FAT numbers are little-endian and often unaligned. */
uint32_t fat_get16(const uint8_t* bytes);
uint32_t fat_get32(const uint8_t* bytes);

/* Returns 1 with the sector in `sector->data`. */
int fat_load_sector(const fat_volume_t* volume, fat_sector_t* sector, uint32_t lba);

int fat_cluster_valid(const fat_volume_t* volume, uint32_t cluster);
uint32_t fat_cluster_lba(const fat_volume_t* volume, uint32_t cluster);

/* The table's value for a cluster: 0 is free. Returns 0 if it can't be read. */
int fat_get_entry(const fat_volume_t* volume, fat_sector_t* sector, uint32_t cluster,
                  uint32_t* value);

/*
 * The cluster after `cluster`, or FAT_CHAIN_END. Returns 0 if the table
 * can't be read or points outside the volume.
 */
int fat_next_cluster(const fat_volume_t* volume, fat_sector_t* sector, uint32_t cluster,
                     uint32_t* next);

/* The next 32-byte slot of a directory, used or not. Same results as fat_dir_next. */
int fat_dir_slot(fat_dir_t* dir, uint8_t** raw);

/* The entry of `directory` named by the `length` characters of `name`: 1, 0 or -1. */
int fat_dir_lookup(const fat_volume_t* volume, const fat_entry_t* directory, const char* name,
                   uint32_t length, fat_entry_t* entry);

/* Ties a long name to its short entry. */
uint8_t fat_short_checksum(const uint8_t* raw);

#endif
