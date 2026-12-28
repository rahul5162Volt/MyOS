#include "vfs_fat.h"

#include "fat.h"
#include "lib/string.h"

static fat_volume_t vfs_fat_volume;

/* The parts of an entry the FAT driver reads from. */
static void vfs_fat_entry(const vfs_node_t* node, fat_entry_t* entry)
{
    entry->first_cluster = node->start;
    entry->size = node->size;
    entry->directory = node->directory;
}

static int vfs_fat_find(const char* path, vfs_node_t* node)
{
    fat_entry_t entry;

    if (!fat_find(&vfs_fat_volume, path, &entry))
    {
        return 0;
    }

    node->start = entry.first_cluster;
    node->size = entry.size;
    node->directory = entry.directory;

    return 1;
}

static int32_t vfs_fat_read(const vfs_node_t* node, uint32_t offset, void* buffer, uint32_t size)
{
    fat_entry_t entry;

    vfs_fat_entry(node, &entry);

    return fat_read(&vfs_fat_volume, &entry, offset, buffer, size);
}

static int vfs_fat_dir_open(const vfs_node_t* directory, void* cursor)
{
    fat_entry_t entry;

    vfs_fat_entry(directory, &entry);

    return fat_dir_open(&vfs_fat_volume, &entry, (fat_dir_t*)cursor);
}

static int vfs_fat_dir_next(void* cursor, vfs_dir_entry_t* result)
{
    fat_entry_t entry;
    int found = fat_dir_next((fat_dir_t*)cursor, &entry);

    if (found == 1)
    {
        /* All of it, so that no kernel memory reaches a program. */
        memset(result, 0, sizeof(*result));
        memcpy(result->name, entry.name, strlen(entry.name));
        result->size = entry.size;
        result->type = entry.directory ? VFS_TYPE_DIRECTORY : VFS_TYPE_FILE;
    }

    return found;
}

_Static_assert(FAT_NAME_MAX <= VFS_NAME_MAX, "FAT names must fit");

const vfs_filesystem_t* vfs_fat_mount(block_device_t* device)
{
    static const vfs_filesystem_t filesystem = {
        vfs_fat_find, vfs_fat_read, sizeof(fat_dir_t), vfs_fat_dir_open, vfs_fat_dir_next,
    };
    fat_volume_t volume;

    if (!fat_mount(&volume, device))
    {
        return 0;
    }

    vfs_fat_volume = volume;

    return &filesystem;
}
