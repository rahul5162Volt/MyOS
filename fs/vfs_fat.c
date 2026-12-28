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
    entry->read_only = 0;
    entry->entry_lba = node->entry_sector;
    entry->entry_offset = node->entry_offset;
}

static void vfs_fat_node(const fat_entry_t* entry, vfs_node_t* node)
{
    node->start = entry->first_cluster;
    node->size = entry->size;
    node->directory = entry->directory;
    node->entry_sector = entry->entry_lba;
    node->entry_offset = entry->entry_offset;
}

static int vfs_fat_error(int error)
{
    switch (error)
    {
        case 0:
            return 0;
        case FAT_ERROR_NOT_FOUND:
            return VFS_ERROR_NOT_FOUND;
        case FAT_ERROR_BAD_NAME:
            return VFS_ERROR_BAD_PATH;
        case FAT_ERROR_NOT_ALLOWED:
            return VFS_ERROR_NOT_WRITABLE;
        case FAT_ERROR_NO_SPACE:
            return VFS_ERROR_NO_SPACE;
        case FAT_ERROR_EXISTS:
            return VFS_ERROR_EXISTS;
        default:
            return VFS_ERROR_IO;
    }
}

static int vfs_fat_find(const char* path, vfs_node_t* node)
{
    fat_entry_t entry;

    if (!fat_find(&vfs_fat_volume, path, &entry))
    {
        return 0;
    }

    vfs_fat_node(&entry, node);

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

static int vfs_fat_create(const char* path, vfs_node_t* node)
{
    fat_entry_t entry;
    int error = fat_create(&vfs_fat_volume, path, &entry);

    if (error == 0)
    {
        vfs_fat_node(&entry, node);
    }

    return vfs_fat_error(error);
}

static int32_t vfs_fat_append(vfs_node_t* node, const void* buffer, uint32_t size)
{
    fat_entry_t entry;

    vfs_fat_entry(node, &entry);

    int32_t result = fat_append(&vfs_fat_volume, &entry, buffer, size);

    vfs_fat_node(&entry, node);

    return result >= 0 ? result : vfs_fat_error(result);
}

static int vfs_fat_remove(const char* path)
{
    return vfs_fat_error(fat_delete(&vfs_fat_volume, path));
}

static int vfs_fat_mkdir(const char* path)
{
    return vfs_fat_error(fat_mkdir(&vfs_fat_volume, path));
}

static int vfs_fat_rename(const char* from, const char* to)
{
    return vfs_fat_error(fat_rename(&vfs_fat_volume, from, to));
}

_Static_assert(FAT_PATH_MAX >= VFS_PATH_MAX, "FAT must take any path");
_Static_assert(FAT_NAME_MAX <= VFS_NAME_MAX, "FAT names must fit");

const vfs_filesystem_t* vfs_fat_mount(block_device_t* device)
{
    static const vfs_filesystem_t filesystem = {
        vfs_fat_find,   vfs_fat_read,   sizeof(fat_dir_t), vfs_fat_dir_open, vfs_fat_dir_next,
        vfs_fat_create, vfs_fat_append, vfs_fat_remove,    vfs_fat_mkdir,    vfs_fat_rename,
    };
    fat_volume_t volume;

    if (!fat_mount(&volume, device))
    {
        return 0;
    }

    vfs_fat_volume = volume;

    return &filesystem;
}
