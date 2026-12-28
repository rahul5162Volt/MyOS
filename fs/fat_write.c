/*
 * Changing a volume: creating, appending, renaming and deleting. Writes are
 * ordered so that power loss between them leaves at worst clusters that
 * are marked used and belong to nothing, never two files sharing one.
 */

#include "fat.h"

#include "fat_internal.h"
#include "lib/string.h"
#include "rtc.h"

#define ENTRY_CREATED_TIME 14
#define ENTRY_CREATED_DATE 16
#define ENTRY_ACCESS_DATE  18
#define ENTRY_WRITE_TIME   22
#define ENTRY_WRITE_DATE   24

#define FAT_EPOCH_YEAR 1980

/* The FAT32 information sector. */
#define INFO_LEAD        0
#define INFO_STRUCT      484
#define INFO_FREE_COUNT  488
#define INFO_NEXT_FREE   492
#define INFO_LEAD_MARK   0x41615252
#define INFO_STRUCT_MARK 0x61417272
#define INFO_UNKNOWN     0xFFFFFFFF

/* The long entries of one name and the short one. */
#define SLOTS_MAX (LONG_PARTS_MAX + 1)

/* Numbered short names tried before giving up. */
#define ALIAS_MAX 9999

typedef struct
{
    uint32_t lba;
    uint32_t offset;
} slot_t;

static void fat_put16(uint8_t* bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

static void fat_put32(uint8_t* bytes, uint32_t value)
{
    fat_put16(bytes, value);
    fat_put16(bytes + 2, value >> 16);
}

static int fat_store_sector(const fat_volume_t* volume, fat_sector_t* sector)
{
    sector->valid = block_write(volume->device, sector->lba, 1, sector->data);

    return sector->valid;
}

/* Writes a sector of the table to every copy of it. */
static int fat_store_table(const fat_volume_t* volume, fat_sector_t* sector)
{
    for (uint32_t i = 0; i < volume->fat_copies; ++i)
    {
        if (!block_write(volume->device, sector->lba + i * volume->fat_sectors, 1, sector->data))
        {
            sector->valid = 0;
            return 0;
        }
    }

    return 1;
}

static int fat_set_entry(const fat_volume_t* volume, fat_sector_t* sector, uint32_t cluster,
                         uint32_t value)
{
    uint32_t offset = cluster * volume->type / 8;
    uint32_t width = volume->type == 32 ? 4 : 2;
    uint32_t mask = volume->type == 32 ? 0x0FFFFFFF : (1u << volume->type) - 1;
    uint32_t shift = volume->type == 12 && (cluster & 1) ? 4 : 0;

    value = (value & mask) << shift;
    mask <<= shift;

    /* Byte by byte, keeping the neighbor's bits. */
    for (uint32_t i = 0; i < width; ++i)
    {
        uint32_t position = offset + i;

        if (!fat_load_sector(volume, sector, volume->fat_lba + position / BLOCK_SECTOR_SIZE))
        {
            return 0;
        }

        uint8_t* byte = &sector->data[position % BLOCK_SECTOR_SIZE];
        uint8_t kept = (uint8_t)(*byte & ~(mask >> (8 * i)));

        *byte = (uint8_t)(kept | (value >> (8 * i)));

        if (i == width - 1 || (position + 1) % BLOCK_SECTOR_SIZE == 0)
        {
            if (!fat_store_table(volume, sector))
            {
                return 0;
            }
        }
    }

    return 1;
}

/* FAT32 records how much is free. Marked unknown rather than kept up to date. */
static int fat_forget_free_count(const fat_volume_t* volume)
{
    fat_sector_t info = {0};

    if (volume->info_lba == 0)
    {
        return 1;
    }

    if (!fat_load_sector(volume, &info, volume->info_lba))
    {
        return 0;
    }

    if (fat_get32(info.data + INFO_LEAD) != INFO_LEAD_MARK ||
        fat_get32(info.data + INFO_STRUCT) != INFO_STRUCT_MARK ||
        (fat_get32(info.data + INFO_FREE_COUNT) == INFO_UNKNOWN &&
         fat_get32(info.data + INFO_NEXT_FREE) == INFO_UNKNOWN))
    {
        return 1;
    }

    fat_put32(info.data + INFO_FREE_COUNT, INFO_UNKNOWN);
    fat_put32(info.data + INFO_NEXT_FREE, INFO_UNKNOWN);

    return fat_store_sector(volume, &info);
}

/* Takes a free cluster and makes it the end of a chain. Returns 0 or a FAT_ERROR_*. */
static int fat_allocate(fat_volume_t* volume, uint32_t* result)
{
    fat_sector_t table = {0};
    uint32_t cluster = volume->next_free;

    for (uint32_t i = 0; i < volume->cluster_count; ++i, ++cluster)
    {
        uint32_t value;

        if (!fat_cluster_valid(volume, cluster))
        {
            cluster = FAT_FIRST_CLUSTER;
        }

        if (!fat_get_entry(volume, &table, cluster, &value))
        {
            return FAT_ERROR_IO;
        }

        if (value == 0)
        {
            if (!fat_forget_free_count(volume) ||
                !fat_set_entry(volume, &table, cluster, FAT_CHAIN_END))
            {
                return FAT_ERROR_IO;
            }

            volume->next_free = cluster + 1;
            *result = cluster;

            return 0;
        }
    }

    return FAT_ERROR_NO_SPACE;
}

static int fat_free_chain(fat_volume_t* volume, uint32_t cluster)
{
    fat_sector_t table = {0};

    if (cluster != 0 && !fat_forget_free_count(volume))
    {
        return FAT_ERROR_IO;
    }

    /* Bounded, and a freed entry reads 0, so a looped chain ends too. */
    for (uint32_t i = 0; i < volume->cluster_count && fat_cluster_valid(volume, cluster); ++i)
    {
        uint32_t next;

        if (!fat_get_entry(volume, &table, cluster, &next) ||
            !fat_set_entry(volume, &table, cluster, 0))
        {
            return FAT_ERROR_IO;
        }

        if (cluster < volume->next_free)
        {
            volume->next_free = cluster;
        }

        cluster = next;
    }

    return 0;
}

/* The clock in the two words a directory entry uses, 0 if unreadable. */
static void fat_now(uint32_t* date, uint32_t* time)
{
    rtc_time_t now;

    *date = 0;
    *time = 0;

    if (rtc_read(&now) && now.year >= FAT_EPOCH_YEAR)
    {
        *date = (uint32_t)(now.year - FAT_EPOCH_YEAR) << 9 | (uint32_t)now.month << 5 | now.day;
        *time = (uint32_t)now.hour << 11 | (uint32_t)now.minute << 5 | now.second / 2;
    }
}

/* Records a file's size and first cluster in its directory entry. */
static int fat_update_entry(const fat_volume_t* volume, const fat_entry_t* file)
{
    fat_sector_t sector = {0};
    uint32_t date;
    uint32_t time;

    if (!fat_load_sector(volume, &sector, file->entry_lba))
    {
        return 0;
    }

    uint8_t* raw = sector.data + file->entry_offset;

    fat_now(&date, &time);
    fat_put16(raw + ENTRY_CLUSTER_LOW, file->first_cluster);
    fat_put16(raw + ENTRY_CLUSTER_HIGH, volume->type == 32 ? file->first_cluster >> 16 : 0);
    fat_put32(raw + ENTRY_FILE_SIZE, file->size);
    fat_put16(raw + ENTRY_WRITE_DATE, date);
    fat_put16(raw + ENTRY_WRITE_TIME, time);
    fat_put16(raw + ENTRY_ACCESS_DATE, date);
    raw[ENTRY_ATTRIBUTES] |= ATTRIBUTE_ARCHIVE;

    return fat_store_sector(volume, &sector);
}

/* The cluster number `index` of a file, growing its chain to reach it. */
static int fat_cluster_at(fat_volume_t* volume, fat_entry_t* file, uint32_t index, uint32_t* result)
{
    fat_sector_t table = {0};
    uint32_t cluster = file->first_cluster;

    if (index >= volume->cluster_count)
    {
        return FAT_ERROR_NO_SPACE;
    }

    if (cluster == 0)
    {
        int error = fat_allocate(volume, &cluster);

        if (error != 0)
        {
            return error;
        }

        file->first_cluster = cluster;
    }

    if (!fat_cluster_valid(volume, cluster))
    {
        return FAT_ERROR_IO;
    }

    for (uint32_t i = 0; i < index; ++i)
    {
        uint32_t next;

        if (!fat_next_cluster(volume, &table, cluster, &next))
        {
            return FAT_ERROR_IO;
        }

        if (next == FAT_CHAIN_END)
        {
            int error = fat_allocate(volume, &next);

            if (error != 0)
            {
                return error;
            }

            /* The allocation changed the table behind this copy of it. */
            table.valid = 0;

            if (!fat_set_entry(volume, &table, cluster, next))
            {
                return FAT_ERROR_IO;
            }
        }

        cluster = next;
    }

    *result = cluster;

    return 0;
}

/* Writes part of one cluster: whole sectors straight from the caller, the edges through a buffer.
 */
static int fat_write_cluster(const fat_volume_t* volume, uint32_t cluster, uint32_t offset,
                             const uint8_t* buffer, uint32_t size)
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

            if (!block_write(volume->device, lba, sectors, buffer))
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

            memcpy(edge.data + skip, buffer, done);

            if (!fat_store_sector(volume, &edge))
            {
                return 0;
            }

            skip = 0;
            ++lba;
        }

        buffer += done;
        size -= done;
    }

    return 1;
}

int32_t fat_append(fat_volume_t* volume, fat_entry_t* file, const void* buffer, uint32_t size)
{
    if (file->directory || file->read_only)
    {
        return FAT_ERROR_NOT_ALLOWED;
    }

    uint32_t room = UINT32_MAX - file->size; /* the largest file FAT records */
    uint32_t cluster_size = volume->sectors_per_cluster * BLOCK_SECTOR_SIZE;
    const uint8_t* from = buffer;
    uint32_t done = 0;
    int error = 0;

    size = size < room ? size : room;
    size = size < INT32_MAX ? size : INT32_MAX;

    if (size == 0)
    {
        return 0;
    }

    while (done < size)
    {
        uint32_t within = file->size % cluster_size;
        uint32_t part = cluster_size - within;
        uint32_t cluster;

        part = part < size - done ? part : size - done;
        error = fat_cluster_at(volume, file, file->size / cluster_size, &cluster);

        if (error == 0 && !fat_write_cluster(volume, cluster, within, from + done, part))
        {
            error = FAT_ERROR_IO;
        }

        if (error != 0)
        {
            break;
        }

        file->size += part;
        done += part;
    }

    /* An empty file owns no clusters. */
    if (file->size == 0 && file->first_cluster != 0)
    {
        fat_free_chain(volume, file->first_cluster);
        file->first_cluster = 0;
    }

    if (!fat_update_entry(volume, file))
    {
        return FAT_ERROR_IO;
    }

    return done > 0 ? (int32_t)done : error;
}

/* Splits a path into the directory it names, looked up, and the last name. */
static int fat_parent(const fat_volume_t* volume, const char* path, fat_entry_t* parent,
                      const char** name)
{
    char directory[FAT_PATH_MAX];
    uint32_t slash = 0;
    uint32_t length = 0;

    for (; path[length] != '\0'; ++length)
    {
        slash = path[length] == '/' ? length + 1 : slash;
    }

    if (length >= FAT_PATH_MAX)
    {
        return FAT_ERROR_BAD_NAME;
    }

    memcpy(directory, path, slash);
    directory[slash] = '\0';
    *name = path + slash;

    return fat_find(volume, directory, parent) && parent->directory ? 0 : FAT_ERROR_NOT_FOUND;
}

static int fat_contains(const char* set, char c)
{
    while (*set != '\0' && *set != c)
    {
        ++set;
    }

    return *set != '\0';
}

/* Whether a file may be given this name. "." and ".." end in a dot. */
static int fat_name_allowed(const char* name, uint32_t length)
{
    if (length == 0 || length > FAT_NAME_MAX || name[length - 1] == '.' || name[length - 1] == ' ')
    {
        return 0;
    }

    for (uint32_t i = 0; i < length; ++i)
    {
        if (name[i] < ' ' || name[i] > '~' || fat_contains("\"*/:<>?\\|", name[i]))
        {
            return 0;
        }
    }

    return 1;
}

static char fat_upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

/* Where the extension's dot is, or `length` if there is none. */
static uint32_t fat_extension_dot(const char* name, uint32_t length)
{
    for (uint32_t i = length; i > 0; --i)
    {
        if (name[i - 1] == '.')
        {
            return i - 1;
        }
    }

    return length;
}

/* Puts one half of a name in 8.3 form. Returns 0 if that would lose something. */
static int fat_exact_part(uint8_t* to, const char* from, uint32_t length, uint32_t limit,
                          int* lower)
{
    int has_lower = 0;
    int has_upper = 0;

    if (length > limit)
    {
        return 0;
    }

    for (uint32_t i = 0; i < length; ++i)
    {
        if (fat_contains(" .+,;=[]", from[i]))
        {
            return 0;
        }

        has_lower = has_lower || (from[i] >= 'a' && from[i] <= 'z');
        has_upper = has_upper || (from[i] >= 'A' && from[i] <= 'Z');
        to[i] = (uint8_t)fat_upper(from[i]);
    }

    *lower = has_lower;

    return !(has_lower && has_upper);
}

/* A name that needs no long entries, such as "notes.txt" or "README". */
static int fat_exact_name(const char* name, uint32_t length, uint8_t* raw, uint8_t* flags)
{
    uint32_t dot = fat_extension_dot(name, length);
    uint32_t extension = dot < length ? length - dot - 1 : 0;
    int lower_base;
    int lower_extension;

    memset(raw, ' ', BASE_LENGTH + EXTENSION_LENGTH);

    if (dot == 0 || !fat_exact_part(raw, name, dot, BASE_LENGTH, &lower_base) ||
        !fat_exact_part(raw + BASE_LENGTH, name + dot + 1, extension, EXTENSION_LENGTH,
                        &lower_extension))
    {
        return 0;
    }

    *flags = (uint8_t)((lower_base ? CASE_LOWER_BASE : 0) |
                       (lower_extension ? CASE_LOWER_EXTENSION : 0));

    return 1;
}

/* Copies what an 8.3 name can hold of a long one. Returns the length. */
static uint32_t fat_alias_part(char* to, const char* from, uint32_t length, uint32_t limit)
{
    uint32_t used = 0;

    for (uint32_t i = 0; i < length && used < limit; ++i)
    {
        if (from[i] != ' ' && from[i] != '.')
        {
            to[used++] = fat_contains("+,;=[]", from[i]) ? '_' : fat_upper(from[i]);
        }
    }

    return used;
}

/* Finds a short name such as "LONGNA~1.TXT" that the directory doesn't have. */
static int fat_alias(const fat_volume_t* volume, const fat_entry_t* parent, const char* name,
                     uint32_t length, uint8_t* raw)
{
    char base[BASE_LENGTH];
    char extension[EXTENSION_LENGTH];

    while (length > 0 && *name == '.')
    {
        ++name;
        --length;
    }

    uint32_t dot = fat_extension_dot(name, length);
    uint32_t base_length = fat_alias_part(base, name, dot, BASE_LENGTH);
    uint32_t extension_length =
        dot < length ? fat_alias_part(extension, name + dot + 1, length - dot - 1, EXTENSION_LENGTH)
                     : 0;

    if (base_length == 0)
    {
        base[base_length++] = '_';
    }

    for (uint32_t number = 1; number <= ALIAS_MAX; ++number)
    {
        char digits[BASE_LENGTH];
        char shown[FAT_SHORT_NAME_MAX + 1];
        uint32_t count = 0;
        fat_entry_t existing;

        for (uint32_t rest = number; rest > 0; rest /= 10)
        {
            digits[count++] = (char)('0' + rest % 10);
        }

        uint32_t keep = BASE_LENGTH - 1 - count;

        keep = keep < base_length ? keep : base_length;
        memset(raw, ' ', BASE_LENGTH + EXTENSION_LENGTH);
        memcpy(raw, base, keep);
        raw[keep] = '~';

        for (uint32_t i = 0; i < count; ++i)
        {
            raw[keep + 1 + i] = (uint8_t)digits[count - 1 - i];
        }

        memcpy(raw + BASE_LENGTH, extension, extension_length);

        uint32_t used = keep + 1 + count;

        memcpy(shown, raw, used);

        if (extension_length > 0)
        {
            shown[used++] = '.';
            memcpy(shown + used, extension, extension_length);
            used += extension_length;
        }

        int found = fat_dir_lookup(volume, parent, shown, used, &existing);

        if (found <= 0)
        {
            return found == 0 ? 0 : FAT_ERROR_IO;
        }
    }

    return FAT_ERROR_NO_SPACE;
}

/* Fills the long entry that holds part `number` (from 1) of a name. */
static void fat_long_entry(uint8_t* raw, const char* name, uint32_t length, uint32_t number,
                           uint32_t parts, uint8_t checksum)
{
    memset(raw, 0, ENTRY_SIZE);
    raw[0] = (uint8_t)(number | (number == parts ? LONG_LAST : 0));
    raw[ENTRY_ATTRIBUTES] = ATTRIBUTE_LONG_NAME;
    raw[LONG_CHECKSUM] = checksum;

    for (uint32_t i = 0; i < LONG_CHARS; ++i)
    {
        uint32_t at = (number - 1) * LONG_CHARS + i;
        uint32_t c = at < length ? (uint8_t)name[at] : at == length ? 0 : 0xFFFF;

        fat_put16(raw + fat_long_offsets[i], c);
    }
}

static int fat_clear_cluster(const fat_volume_t* volume, uint32_t cluster)
{
    fat_sector_t empty = {0};

    for (uint32_t i = 0; i < volume->sectors_per_cluster; ++i)
    {
        empty.lba = fat_cluster_lba(volume, cluster) + i;

        if (!fat_store_sector(volume, &empty))
        {
            return 0;
        }
    }

    return 1;
}

/* Gives a directory one more cluster, empty, after `last`. */
static int fat_grow_directory(fat_volume_t* volume, uint32_t last, uint32_t* result)
{
    fat_sector_t table = {0};
    int error = fat_allocate(volume, result);

    if (error != 0)
    {
        return error;
    }

    /* Emptied before it is linked, so the directory never lists old data. */
    if (!fat_clear_cluster(volume, *result))
    {
        return FAT_ERROR_IO;
    }

    return fat_set_entry(volume, &table, last, *result) ? 0 : FAT_ERROR_IO;
}

/* Finds `count` unused slots in a row, growing the directory if it must. */
static int fat_free_slots(fat_volume_t* volume, const fat_entry_t* parent, slot_t* slots,
                          uint32_t count)
{
    fat_dir_t dir;
    uint32_t found = 0;

    if (!fat_dir_open(volume, parent, &dir))
    {
        return FAT_ERROR_IO;
    }

    while (found < count)
    {
        uint8_t* raw;
        int result = fat_dir_slot(&dir, &raw);

        if (result < 0)
        {
            return FAT_ERROR_IO;
        }

        if (result == 0)
        {
            uint32_t next;

            /* The root of FAT12 and FAT16 has a fixed size. */
            if (dir.cluster == 0)
            {
                return FAT_ERROR_NO_SPACE;
            }

            int error = fat_grow_directory(volume, dir.cluster, &next);

            if (error != 0)
            {
                return error;
            }

            dir.cluster = next;
            dir.index = 0;
            dir.sector.valid = 0;
        }
        else if (raw[0] == ENTRY_END || raw[0] == ENTRY_DELETED)
        {
            slots[found].lba = dir.sector.lba;
            slots[found].offset = (uint32_t)(raw - dir.sector.data);
            ++found;
        }
        else
        {
            found = 0;
        }
    }

    return 0;
}

/* A short entry for something made now, without its name. */
static void fat_new_entry(uint8_t* raw, uint8_t attributes, uint32_t cluster)
{
    uint32_t date;
    uint32_t time;

    fat_now(&date, &time);
    memset(raw, 0, ENTRY_SIZE);
    raw[ENTRY_ATTRIBUTES] = attributes;
    fat_put16(raw + ENTRY_CREATED_TIME, time);
    fat_put16(raw + ENTRY_CREATED_DATE, date);
    fat_put16(raw + ENTRY_ACCESS_DATE, date);
    fat_put16(raw + ENTRY_WRITE_TIME, time);
    fat_put16(raw + ENTRY_WRITE_DATE, date);
    fat_put16(raw + ENTRY_CLUSTER_LOW, cluster);
    fat_put16(raw + ENTRY_CLUSTER_HIGH, cluster >> 16);
}

/* Where a new name goes, and the short name it gets there. */
typedef struct
{
    slot_t slots[SLOTS_MAX];
    uint32_t parts; /* long entries, before the short one */
    uint8_t short_name[BASE_LENGTH + EXTENSION_LENGTH];
    uint8_t flags;
} place_t;

/* Finds room for a name in a directory, before anything is written for it. */
static int fat_reserve(fat_volume_t* volume, const fat_entry_t* parent, const char* name,
                       uint32_t length, place_t* place)
{
    place->parts = 0;
    place->flags = 0;

    if (!fat_exact_name(name, length, place->short_name, &place->flags))
    {
        int error = fat_alias(volume, parent, name, length, place->short_name);

        if (error != 0)
        {
            return error;
        }

        place->parts = (length + LONG_CHARS - 1) / LONG_CHARS;
    }

    return fat_free_slots(volume, parent, place->slots, place->parts + 1);
}

/* Writes a name's entries: the long ones first, then `entry` under the short name. */
static int fat_write_entry(const fat_volume_t* volume, const char* name, uint32_t length,
                           const place_t* place, const uint8_t* entry)
{
    fat_sector_t sector = {0};
    uint32_t parts = place->parts;

    for (uint32_t i = 0; i <= parts; ++i)
    {
        const slot_t* slot = &place->slots[i];

        if (!fat_load_sector(volume, &sector, slot->lba))
        {
            return FAT_ERROR_IO;
        }

        uint8_t* raw = sector.data + slot->offset;

        if (i < parts)
        {
            fat_long_entry(raw, name, length, parts - i, parts,
                           fat_short_checksum(place->short_name));
        }
        else
        {
            memcpy(raw, entry, ENTRY_SIZE);
            memcpy(raw, place->short_name, sizeof(place->short_name));
            raw[ENTRY_CASE] = place->flags;
        }

        /* Each sector once, when its last slot is filled. */
        if ((i == parts || place->slots[i + 1].lba != slot->lba) &&
            !fat_store_sector(volume, &sector))
        {
            return FAT_ERROR_IO;
        }
    }

    return 0;
}

/* Reserves a place for a name and writes `entry` there. */
static int fat_add_entry(fat_volume_t* volume, const fat_entry_t* parent, const char* name,
                         uint32_t length, const uint8_t* entry)
{
    place_t place;
    int error = fat_reserve(volume, parent, name, length, &place);

    return error != 0 ? error : fat_write_entry(volume, name, length, &place, entry);
}

int fat_create(fat_volume_t* volume, const char* path, fat_entry_t* entry)
{
    fat_entry_t parent;
    const char* name;
    int error = fat_parent(volume, path, &parent, &name);

    if (error != 0)
    {
        return error;
    }

    uint32_t length = (uint32_t)strlen(name);

    if (!fat_name_allowed(name, length))
    {
        return FAT_ERROR_BAD_NAME;
    }

    int found = fat_dir_lookup(volume, &parent, name, length, entry);

    if (found < 0)
    {
        return FAT_ERROR_IO;
    }

    if (found == 1)
    {
        if (entry->directory || entry->read_only)
        {
            return FAT_ERROR_NOT_ALLOWED;
        }

        uint32_t first = entry->first_cluster;

        /* The entry lets go of the clusters before they are free. */
        entry->first_cluster = 0;
        entry->size = 0;

        return fat_update_entry(volume, entry) ? fat_free_chain(volume, first) : FAT_ERROR_IO;
    }

    uint8_t raw[ENTRY_SIZE];

    fat_new_entry(raw, ATTRIBUTE_ARCHIVE, 0);
    error = fat_add_entry(volume, &parent, name, length, raw);

    if (error != 0)
    {
        return error;
    }

    return fat_dir_lookup(volume, &parent, name, length, entry) == 1 ? 0 : FAT_ERROR_IO;
}

/* Marks the slot unused. */
static int fat_erase_slot(const fat_volume_t* volume, const slot_t* slot)
{
    fat_sector_t sector = {0};

    if (!fat_load_sector(volume, &sector, slot->lba))
    {
        return 0;
    }

    sector.data[slot->offset] = ENTRY_DELETED;

    return fat_store_sector(volume, &sector);
}

/* Erases a file's short entry and the long ones before it. */
static int fat_erase_entry(const fat_volume_t* volume, const fat_entry_t* parent,
                           const fat_entry_t* file)
{
    fat_dir_t dir;
    slot_t slots[SLOTS_MAX];
    uint32_t count = 0;
    uint8_t* raw;

    if (!fat_dir_open(volume, parent, &dir))
    {
        return 0;
    }

    while (fat_dir_slot(&dir, &raw) == 1)
    {
        slot_t here = {dir.sector.lba, (uint32_t)(raw - dir.sector.data)};

        if (here.lba == file->entry_lba && here.offset == file->entry_offset)
        {
            /* The short entry first: orphaned long ones are ignored. */
            int ok = fat_erase_slot(volume, &here);

            for (uint32_t i = 0; ok && i < count; ++i)
            {
                ok = fat_erase_slot(volume, &slots[i]);
            }

            return ok;
        }

        if (raw[0] != ENTRY_DELETED && raw[ENTRY_ATTRIBUTES] == ATTRIBUTE_LONG_NAME &&
            count < SLOTS_MAX)
        {
            slots[count++] = here;
        }
        else
        {
            count = 0;
        }
    }

    return 0;
}

int fat_delete(fat_volume_t* volume, const char* path)
{
    fat_entry_t parent;
    fat_entry_t file;
    const char* name;
    int error = fat_parent(volume, path, &parent, &name);

    if (error != 0)
    {
        return error;
    }

    int found = fat_dir_lookup(volume, &parent, name, (uint32_t)strlen(name), &file);

    if (found != 1)
    {
        return found == 0 ? FAT_ERROR_NOT_FOUND : FAT_ERROR_IO;
    }

    if (file.directory || file.read_only)
    {
        return FAT_ERROR_NOT_ALLOWED;
    }

    if (!fat_erase_entry(volume, &parent, &file))
    {
        return FAT_ERROR_IO;
    }

    return fat_free_chain(volume, file.first_cluster);
}

/* Fills a new directory's cluster: empty but for "." and "..". */
static int fat_start_directory(const fat_volume_t* volume, const fat_entry_t* parent,
                               uint32_t cluster)
{
    fat_sector_t sector = {0};
    /* ".." names the root as cluster 0, even where the root has one. */
    uint32_t up = parent->entry_lba == 0 ? 0 : parent->first_cluster;

    if (!fat_clear_cluster(volume, cluster))
    {
        return 0;
    }

    sector.lba = fat_cluster_lba(volume, cluster);
    fat_new_entry(sector.data, ATTRIBUTE_DIRECTORY, cluster);
    fat_new_entry(sector.data + ENTRY_SIZE, ATTRIBUTE_DIRECTORY, up);
    memset(sector.data, ' ', BASE_LENGTH + EXTENSION_LENGTH);
    memset(sector.data + ENTRY_SIZE, ' ', BASE_LENGTH + EXTENSION_LENGTH);
    memcpy(sector.data, ".", 1);
    memcpy(sector.data + ENTRY_SIZE, "..", 2);

    return fat_store_sector(volume, &sector);
}

int fat_mkdir(fat_volume_t* volume, const char* path)
{
    fat_entry_t parent;
    fat_entry_t existing;
    const char* name;
    int error = fat_parent(volume, path, &parent, &name);

    if (error != 0)
    {
        return error;
    }

    uint32_t length = (uint32_t)strlen(name);

    if (!fat_name_allowed(name, length))
    {
        return FAT_ERROR_BAD_NAME;
    }

    int found = fat_dir_lookup(volume, &parent, name, length, &existing);

    if (found != 0)
    {
        return found == 1 ? FAT_ERROR_EXISTS : FAT_ERROR_IO;
    }

    uint8_t raw[ENTRY_SIZE];
    uint32_t cluster;

    error = fat_allocate(volume, &cluster);

    if (error != 0)
    {
        return error;
    }

    /* Complete before it is named, so no listing sees old data. */
    fat_new_entry(raw, ATTRIBUTE_DIRECTORY, cluster);
    error = fat_start_directory(volume, &parent, cluster)
                ? fat_add_entry(volume, &parent, name, length, raw)
                : FAT_ERROR_IO;

    if (error != 0)
    {
        fat_free_chain(volume, cluster);
    }

    return error;
}

int fat_rename(fat_volume_t* volume, const char* from, const char* to)
{
    fat_entry_t parent;
    fat_entry_t new_parent;
    fat_entry_t file;
    fat_entry_t existing;
    const char* name;
    const char* new_name;
    int error = fat_parent(volume, from, &parent, &name);

    if (error != 0)
    {
        return error;
    }

    int found = fat_dir_lookup(volume, &parent, name, (uint32_t)strlen(name), &file);

    if (found != 1)
    {
        return found == 0 ? FAT_ERROR_NOT_FOUND : FAT_ERROR_IO;
    }

    error = fat_parent(volume, to, &new_parent, &new_name);

    if (error != 0)
    {
        return error;
    }

    uint32_t length = (uint32_t)strlen(new_name);

    if (!fat_name_allowed(new_name, length))
    {
        return FAT_ERROR_BAD_NAME;
    }

    /* Moving a directory would need its ".." changed and loops ruled out. */
    if (file.read_only || (file.directory && new_parent.first_cluster != parent.first_cluster))
    {
        return FAT_ERROR_NOT_ALLOWED;
    }

    found = fat_dir_lookup(volume, &new_parent, new_name, length, &existing);

    if (found < 0)
    {
        return FAT_ERROR_IO;
    }

    /* Finding itself is a change of case. */
    if (found == 1 &&
        (existing.entry_lba != file.entry_lba || existing.entry_offset != file.entry_offset))
    {
        return FAT_ERROR_EXISTS;
    }

    fat_sector_t sector = {0};
    uint8_t raw[ENTRY_SIZE];
    place_t place;

    if (!fat_load_sector(volume, &sector, file.entry_lba))
    {
        return FAT_ERROR_IO;
    }

    memcpy(raw, sector.data + file.entry_offset, ENTRY_SIZE);
    error = fat_reserve(volume, &new_parent, new_name, length, &place);

    if (error != 0)
    {
        return error;
    }

    /*
     * The old name goes first: power lost in between loses the file's
     * name, but never leaves two names on one chain.
     */
    if (!fat_erase_entry(volume, &parent, &file))
    {
        return FAT_ERROR_IO;
    }

    return fat_write_entry(volume, new_name, length, &place, raw);
}
