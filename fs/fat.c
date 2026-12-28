/* Mounting, the allocation table and file contents. */

#include "fat.h"

#include "fat_internal.h"
#include "lib/string.h"

/* Offsets in the boot sector. */
#define BPB_BYTES_PER_SECTOR    11
#define BPB_SECTORS_PER_CLUSTER 13
#define BPB_RESERVED_SECTORS    14
#define BPB_FAT_COUNT           16
#define BPB_ROOT_ENTRIES        17
#define BPB_TOTAL_SECTORS_16    19
#define BPB_FAT_SECTORS_16      22
#define BPB_TOTAL_SECTORS_32    32
#define BPB_FAT_SECTORS_32      36
#define BPB_EXT_FLAGS           40
#define BPB_ROOT_CLUSTER        44
#define BPB_INFO_SECTOR         48
#define BOOT_SIGNATURE          510

/* BPB_EXT_FLAGS: only one FAT is up to date, and which one. */
#define FAT_SINGLE_ACTIVE 0x80
#define FAT_ACTIVE_MASK   0x0F

/* The cluster count alone decides the FAT type. */
#define FAT12_CLUSTER_LIMIT 4085
#define FAT16_CLUSTER_LIMIT 65525

#define FAT_DIR_ENTRY_SIZE 32

/* Master boot record. */
#define MBR_TABLE         446
#define MBR_ENTRIES       4
#define MBR_ENTRY_SIZE    16
#define MBR_ENTRY_TYPE    4
#define MBR_ENTRY_START   8
#define MBR_ENTRY_SECTORS 12
#define MBR_BOOTABLE      0x80

uint32_t fat_get16(const uint8_t* bytes)
{
    return bytes[0] | (uint32_t)bytes[1] << 8;
}

uint32_t fat_get32(const uint8_t* bytes)
{
    return fat_get16(bytes) | fat_get16(bytes + 2) << 16;
}

int fat_load_sector(const fat_volume_t* volume, fat_sector_t* sector, uint32_t lba)
{
    if (sector->valid && sector->lba == lba)
    {
        return 1;
    }

    sector->lba = lba;
    sector->valid = block_read(volume->device, lba, 1, sector->data);

    return sector->valid;
}

static int fat_signature_present(const uint8_t* data)
{
    return data[BOOT_SIGNATURE] == 0x55 && data[BOOT_SIGNATURE + 1] == 0xAA;
}

/* Fills `volume` from a boot sector at `start`, within `limit` sectors. */
static int fat_parse(fat_volume_t* volume, const uint8_t* data, uint32_t start, uint32_t limit)
{
    /* A boot sector starts with a jump over the parameters. */
    if (!fat_signature_present(data) || (data[0] != 0xEB && data[0] != 0xE9) ||
        fat_get16(data + BPB_BYTES_PER_SECTOR) != BLOCK_SECTOR_SIZE)
    {
        return 0;
    }

    uint32_t per_cluster = data[BPB_SECTORS_PER_CLUSTER];
    uint32_t reserved = fat_get16(data + BPB_RESERVED_SECTORS);
    uint32_t fats = data[BPB_FAT_COUNT];
    uint32_t root_entries = fat_get16(data + BPB_ROOT_ENTRIES);
    uint32_t total = fat_get16(data + BPB_TOTAL_SECTORS_16);
    uint32_t fat_sectors = fat_get16(data + BPB_FAT_SECTORS_16);
    int large_fat = fat_sectors == 0;

    total = total ? total : fat_get32(data + BPB_TOTAL_SECTORS_32);
    fat_sectors = large_fat ? fat_get32(data + BPB_FAT_SECTORS_32) : fat_sectors;

    if (per_cluster == 0 || (per_cluster & (per_cluster - 1)) != 0 || reserved == 0 || fats == 0 ||
        fats > 2 || fat_sectors == 0 || total > limit || fat_sectors > total / fats)
    {
        return 0;
    }

    uint32_t root_sectors =
        (root_entries * FAT_DIR_ENTRY_SIZE + BLOCK_SECTOR_SIZE - 1) / BLOCK_SECTOR_SIZE;
    uint32_t table_sectors = fats * fat_sectors;

    if (reserved + root_sectors >= total || table_sectors >= total - reserved - root_sectors)
    {
        return 0;
    }

    uint32_t data_offset = reserved + table_sectors + root_sectors;
    uint32_t clusters = (total - data_offset) / per_cluster;
    uint32_t type = clusters < FAT12_CLUSTER_LIMIT ? 12 : clusters < FAT16_CLUSTER_LIMIT ? 16 : 32;
    uint32_t active = 0;

    /* FAT32 moved the root directory into the data area and widened the FAT size. */
    if ((type == 32) != large_fat || (type == 32) != (root_entries == 0))
    {
        return 0;
    }

    uint64_t table_bits = (uint64_t)(clusters + FAT_FIRST_CLUSTER) * type;

    if (table_bits > (uint64_t)fat_sectors * BLOCK_SECTOR_SIZE * 8)
    {
        return 0;
    }

    if (type == 32 && (data[BPB_EXT_FLAGS] & FAT_SINGLE_ACTIVE))
    {
        active = data[BPB_EXT_FLAGS] & FAT_ACTIVE_MASK;

        if (active >= fats)
        {
            return 0;
        }
    }

    volume->type = type;
    volume->sectors_per_cluster = per_cluster;
    volume->cluster_count = clusters;
    volume->fat_lba = start + reserved + active * fat_sectors;
    volume->root_lba = start + reserved + table_sectors;
    volume->root_sectors = root_sectors;
    volume->data_lba = start + data_offset;
    volume->root_cluster = type == 32 ? fat_get32(data + BPB_ROOT_CLUSTER) : 0;

    int single = type == 32 && (data[BPB_EXT_FLAGS] & FAT_SINGLE_ACTIVE);
    uint32_t info = type == 32 ? fat_get16(data + BPB_INFO_SECTOR) : 0;

    volume->fat_sectors = fat_sectors;
    volume->fat_copies = single ? 1 : fats;
    volume->info_lba = info != 0 && info < reserved ? start + info : 0;
    volume->next_free = FAT_FIRST_CLUSTER;

    return type != 32 || fat_cluster_valid(volume, volume->root_cluster);
}

static int fat_partition_type(uint8_t type)
{
    /* FAT12, FAT16 and FAT32, with and without LBA. */
    return type == 0x01 || type == 0x04 || type == 0x06 || type == 0x0B || type == 0x0C ||
           type == 0x0E;
}

int fat_mount(fat_volume_t* volume, block_device_t* device)
{
    fat_sector_t first = {0};
    fat_sector_t boot = {0};

    if (device == 0)
    {
        return 0;
    }

    volume->device = device;

    if (!fat_load_sector(volume, &first, 0))
    {
        return 0;
    }

    /* A disk without partitions. */
    if (fat_parse(volume, first.data, 0, device->sector_count))
    {
        return 1;
    }

    if (!fat_signature_present(first.data))
    {
        return 0;
    }

    for (uint32_t i = 0; i < MBR_ENTRIES; ++i)
    {
        const uint8_t* entry = first.data + MBR_TABLE + i * MBR_ENTRY_SIZE;
        uint32_t start = fat_get32(entry + MBR_ENTRY_START);
        uint32_t sectors = fat_get32(entry + MBR_ENTRY_SECTORS);

        if ((entry[0] & ~MBR_BOOTABLE) != 0 || !fat_partition_type(entry[MBR_ENTRY_TYPE]) ||
            start == 0 || start >= device->sector_count || sectors > device->sector_count - start)
        {
            continue;
        }

        if (fat_load_sector(volume, &boot, start) && fat_parse(volume, boot.data, start, sectors))
        {
            return 1;
        }
    }

    return 0;
}

int fat_cluster_valid(const fat_volume_t* volume, uint32_t cluster)
{
    return cluster >= FAT_FIRST_CLUSTER && cluster - FAT_FIRST_CLUSTER < volume->cluster_count;
}

uint32_t fat_cluster_lba(const fat_volume_t* volume, uint32_t cluster)
{
    return volume->data_lba + (cluster - FAT_FIRST_CLUSTER) * volume->sectors_per_cluster;
}

int fat_get_entry(const fat_volume_t* volume, fat_sector_t* sector, uint32_t cluster,
                  uint32_t* result)
{
    uint32_t offset = cluster * volume->type / 8;
    uint32_t width = volume->type == 32 ? 4 : 2;
    uint32_t value = 0;

    /* Byte by byte, because a FAT12 entry can straddle two sectors. */
    for (uint32_t i = 0; i < width; ++i)
    {
        uint32_t position = offset + i;

        if (!fat_load_sector(volume, sector, volume->fat_lba + position / BLOCK_SECTOR_SIZE))
        {
            return 0;
        }

        value |= (uint32_t)sector->data[position % BLOCK_SECTOR_SIZE] << (8 * i);
    }

    uint32_t mask = volume->type == 32 ? 0x0FFFFFFF : (1u << volume->type) - 1;

    /* Two FAT12 entries share three bytes; odd ones sit in the high bits. */
    if (volume->type == 12 && (cluster & 1))
    {
        value >>= 4;
    }

    *result = value & mask;

    return 1;
}

int fat_next_cluster(const fat_volume_t* volume, fat_sector_t* sector, uint32_t cluster,
                     uint32_t* next)
{
    uint32_t mask = volume->type == 32 ? 0x0FFFFFFF : (1u << volume->type) - 1;
    uint32_t value;

    if (!fat_get_entry(volume, sector, cluster, &value))
    {
        return 0;
    }

    /* The top eight values all mark the end of a chain. */
    if (value >= mask - 7)
    {
        *next = FAT_CHAIN_END;
        return 1;
    }

    *next = value;

    return fat_cluster_valid(volume, value);
}

/* Copies part of one cluster: whole sectors straight to the caller, the edges through a buffer. */
static int fat_read_cluster(const fat_volume_t* volume, uint32_t cluster, uint32_t offset,
                            uint8_t* buffer, uint32_t size)
{
    uint32_t lba = fat_cluster_lba(volume, cluster) + offset / BLOCK_SECTOR_SIZE;
    uint32_t skip = offset % BLOCK_SECTOR_SIZE;
    fat_sector_t edge = {0};

    while (size > 0)
    {
        uint32_t done;

        if (skip == 0 && size >= BLOCK_SECTOR_SIZE)
        {
            uint32_t sectors = size / BLOCK_SECTOR_SIZE;

            if (!block_read(volume->device, lba, sectors, buffer))
            {
                return 0;
            }

            done = sectors * BLOCK_SECTOR_SIZE;
            lba += sectors;
        }
        else
        {
            done = BLOCK_SECTOR_SIZE - skip;
            done = done < size ? done : size;

            if (!fat_load_sector(volume, &edge, lba))
            {
                return 0;
            }

            memcpy(buffer, edge.data + skip, done);
            skip = 0;
            ++lba;
        }

        buffer += done;
        size -= done;
    }

    return 1;
}

int32_t fat_read(const fat_volume_t* volume, const fat_entry_t* file, uint32_t offset, void* buffer,
                 uint32_t size)
{
    if (file->directory)
    {
        return -1;
    }

    if (offset >= file->size)
    {
        return 0;
    }

    uint32_t left = file->size - offset;

    left = size < left ? size : left;
    left = left < INT32_MAX ? left : INT32_MAX;

    uint32_t cluster_size = volume->sectors_per_cluster * BLOCK_SECTOR_SIZE;
    uint32_t cluster = file->first_cluster;
    uint32_t skip = offset / cluster_size;
    uint32_t within = offset % cluster_size;
    uint8_t* to = buffer;
    int32_t total = (int32_t)left;
    fat_sector_t table = {0};

    if (!fat_cluster_valid(volume, cluster))
    {
        return -1;
    }

    while (left > 0)
    {
        if (skip == 0)
        {
            uint32_t part = cluster_size - within;

            part = part < left ? part : left;

            if (!fat_read_cluster(volume, cluster, within, to, part))
            {
                return -1;
            }

            to += part;
            left -= part;
            within = 0;
        }
        else
        {
            --skip;
        }

        /* The chain must not end while the size says there is more. */
        if (left > 0 &&
            (!fat_next_cluster(volume, &table, cluster, &cluster) || cluster == FAT_CHAIN_END))
        {
            return -1;
        }
    }

    return total;
}
