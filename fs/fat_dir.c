/* Directories, names and paths. */

#include "fat.h"

#include "fat_internal.h"
#include "lib/string.h"

#define ENTRY_KANJI 0x05 /* stands for a name that really starts with 0xE5 */

#define LONG_NUMBER_MASK 0x1F

const uint8_t fat_long_offsets[LONG_CHARS] = {1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};

typedef struct
{
    char name[LONG_PARTS_MAX * LONG_CHARS + 1];
    uint32_t next; /* part number still expected; 0 once complete */
    uint8_t checksum;
    int active;
} long_name_t;

static char fat_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

static char fat_ascii(uint32_t c)
{
    return c >= ' ' && c <= '~' ? (char)c : '?';
}

static void long_name_add(long_name_t* name, const uint8_t* raw)
{
    uint32_t number = raw[0] & LONG_NUMBER_MASK;

    if (raw[0] & LONG_LAST)
    {
        name->active = number >= 1 && number <= LONG_PARTS_MAX;
        name->next = number;
        name->checksum = raw[LONG_CHECKSUM];
        memset(name->name, 0, sizeof(name->name));
    }

    if (!name->active || number == 0 || number != name->next ||
        raw[LONG_CHECKSUM] != name->checksum)
    {
        name->active = 0;
        return;
    }

    for (uint32_t i = 0; i < LONG_CHARS; ++i)
    {
        uint32_t c = fat_get16(raw + fat_long_offsets[i]);

        if (c == 0)
        {
            break;
        }

        name->name[(number - 1) * LONG_CHARS + i] = fat_ascii(c);
    }

    --name->next;
}

/* Checked, so a stale long name is not picked up. */
uint8_t fat_short_checksum(const uint8_t* raw)
{
    uint8_t sum = 0;

    for (uint32_t i = 0; i < BASE_LENGTH + EXTENSION_LENGTH; ++i)
    {
        sum = (uint8_t)(((sum & 1) << 7) + (sum >> 1) + raw[i]);
    }

    return sum;
}

/* Appends one space-padded half of an 8.3 name. */
static uint32_t fat_copy_part(char* to, const uint8_t* from, uint32_t length, int lower)
{
    while (length > 0 && from[length - 1] == ' ')
    {
        --length;
    }

    for (uint32_t i = 0; i < length; ++i)
    {
        char c = fat_ascii(from[i]);

        to[i] = lower ? fat_lower(c) : c;
    }

    return length;
}

static void fat_short_name(const uint8_t* raw, char* name)
{
    uint8_t base[BASE_LENGTH];

    memcpy(base, raw, BASE_LENGTH);

    if (base[0] == ENTRY_KANJI)
    {
        base[0] = ENTRY_DELETED;
    }

    uint32_t length = fat_copy_part(name, base, BASE_LENGTH, raw[ENTRY_CASE] & CASE_LOWER_BASE);

    if (raw[BASE_LENGTH] != ' ')
    {
        name[length++] = '.';
        length += fat_copy_part(name + length, raw + BASE_LENGTH, EXTENSION_LENGTH,
                                raw[ENTRY_CASE] & CASE_LOWER_EXTENSION);
    }

    name[length] = '\0';
}

static void fat_fill_entry(const fat_volume_t* volume, const uint8_t* raw,
                           const long_name_t* long_name, fat_entry_t* entry)
{
    fat_short_name(raw, entry->short_name);

    if (long_name->active && long_name->next == 0 && long_name->checksum == fat_short_checksum(raw))
    {
        size_t length = strlen(long_name->name);

        length = length < FAT_NAME_MAX ? length : FAT_NAME_MAX;
        memcpy(entry->name, long_name->name, length);
        entry->name[length] = '\0';
    }
    else
    {
        memcpy(entry->name, entry->short_name, sizeof(entry->short_name));
    }

    entry->directory = (raw[ENTRY_ATTRIBUTES] & ATTRIBUTE_DIRECTORY) != 0;
    entry->read_only = (raw[ENTRY_ATTRIBUTES] & ATTRIBUTE_READ_ONLY) != 0;
    entry->size = entry->directory ? 0 : fat_get32(raw + ENTRY_FILE_SIZE);
    entry->first_cluster = fat_get16(raw + ENTRY_CLUSTER_LOW);

    /* The high half is only meaningful on FAT32. */
    if (volume->type == 32)
    {
        entry->first_cluster |= fat_get16(raw + ENTRY_CLUSTER_HIGH) << 16;
    }
}

static void fat_root(const fat_volume_t* volume, fat_entry_t* entry)
{
    memset(entry, 0, sizeof(*entry));
    entry->directory = 1;
    entry->first_cluster = volume->root_cluster;
}

int fat_dir_open(const fat_volume_t* volume, const fat_entry_t* directory, fat_dir_t* dir)
{
    if (!directory->directory)
    {
        return 0;
    }

    memset(dir, 0, sizeof(*dir));
    dir->volume = volume;
    dir->cluster = directory->first_cluster;

    /* Only the fixed root of FAT12 and FAT16 has no cluster. */
    return fat_cluster_valid(volume, dir->cluster) ||
           (dir->cluster == 0 && volume->root_sectors != 0);
}

int fat_dir_slot(fat_dir_t* dir, uint8_t** raw)
{
    const fat_volume_t* volume = dir->volume;
    uint32_t lba;

    if (dir->cluster == 0)
    {
        if (dir->index >= volume->root_sectors * ENTRIES_PER_SECTOR)
        {
            return 0;
        }

        lba = volume->root_lba + dir->index / ENTRIES_PER_SECTOR;
    }
    else
    {
        if (dir->index == volume->sectors_per_cluster * ENTRIES_PER_SECTOR)
        {
            uint32_t next;

            if (!fat_next_cluster(volume, &dir->sector, dir->cluster, &next))
            {
                return -1;
            }

            if (next == FAT_CHAIN_END)
            {
                return 0;
            }

            /* A chain longer than the volume goes in a circle. */
            if (++dir->clusters_seen >= volume->cluster_count)
            {
                return -1;
            }

            dir->cluster = next;
            dir->index = 0;
        }

        lba = fat_cluster_lba(volume, dir->cluster) + dir->index / ENTRIES_PER_SECTOR;
    }

    if (!fat_load_sector(volume, &dir->sector, lba))
    {
        return -1;
    }

    *raw = dir->sector.data + (dir->index % ENTRIES_PER_SECTOR) * ENTRY_SIZE;
    ++dir->index;

    return 1;
}

int fat_dir_next(fat_dir_t* dir, fat_entry_t* entry)
{
    long_name_t long_name;

    long_name.active = 0;

    while (!dir->finished)
    {
        uint8_t* raw;
        int result = fat_dir_slot(dir, &raw);

        if (result < 0)
        {
            dir->finished = 1;
            return -1;
        }

        if (result == 0 || raw[0] == ENTRY_END)
        {
            break;
        }

        if (raw[0] == ENTRY_DELETED)
        {
            long_name.active = 0;
        }
        else if (raw[ENTRY_ATTRIBUTES] == ATTRIBUTE_LONG_NAME)
        {
            long_name_add(&long_name, raw);
        }
        else if ((raw[ENTRY_ATTRIBUTES] & ATTRIBUTE_VOLUME_LABEL) || raw[0] == '.')
        {
            long_name.active = 0; /* the label, "." and ".." are not listed */
        }
        else
        {
            fat_fill_entry(dir->volume, raw, &long_name, entry);
            entry->entry_lba = dir->sector.lba;
            entry->entry_offset = (uint32_t)(raw - dir->sector.data);
            return 1;
        }
    }

    dir->finished = 1;

    return 0;
}

/* Whether `name` is exactly the path component of `length` characters, ignoring case. */
static int fat_name_matches(const char* name, const char* component, uint32_t length)
{
    for (uint32_t i = 0; i < length; ++i)
    {
        if (name[i] == '\0' || fat_lower(name[i]) != fat_lower(component[i]))
        {
            return 0;
        }
    }

    return name[length] == '\0';
}

int fat_dir_lookup(const fat_volume_t* volume, const fat_entry_t* directory, const char* name,
                   uint32_t length, fat_entry_t* entry)
{
    fat_dir_t dir;
    fat_entry_t found;
    int result;

    if (!fat_dir_open(volume, directory, &dir))
    {
        return -1;
    }

    while ((result = fat_dir_next(&dir, &found)) == 1)
    {
        if (fat_name_matches(found.name, name, length) ||
            fat_name_matches(found.short_name, name, length))
        {
            *entry = found;
            break;
        }
    }

    return result;
}

int fat_find(const fat_volume_t* volume, const char* path, fat_entry_t* entry)
{

    fat_root(volume, entry);

    while (*path != '\0')
    {
        if (*path == '/')
        {
            /* "file/" is not a file. */
            if (!entry->directory)
            {
                return 0;
            }

            ++path;
            continue;
        }

        uint32_t length = 0;

        while (path[length] != '\0' && path[length] != '/')
        {
            ++length;
        }

        if (!entry->directory || fat_dir_lookup(volume, entry, path, length, entry) != 1)
        {
            return 0;
        }

        path += length;
    }

    return 1;
}
