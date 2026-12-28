#include "vfs.h"

#include "heap.h"
#include "vfs_fat.h"

struct vfs_file
{
    vfs_node_t node;
    uint32_t offset;              /* files: where the next read starts */
    _Alignas(8) uint8_t cursor[]; /* directories: the filesystem's position */
};

/* The volume at "/", or 0. */
static const vfs_filesystem_t* vfs_root;

int vfs_mount(block_device_t* device)
{
    const vfs_filesystem_t* filesystem = vfs_fat_mount(device);

    if (filesystem == 0)
    {
        return 0;
    }

    vfs_root = filesystem;

    return 1;
}

int vfs_mount_first(void)
{
    for (uint32_t i = 0; i < block_device_count(); ++i)
    {
        if (vfs_mount(block_get(i)))
        {
            return 1;
        }
    }

    return 0;
}

void vfs_unmount(void)
{
    vfs_root = 0;
}

/* 0 with the node of an absolute path, or an error. */
static int vfs_lookup(const char* path, vfs_node_t* node)
{
    uint32_t length = 0;

    while (length < VFS_PATH_MAX && path[length] != '\0')
    {
        ++length;
    }

    if (path[0] != '/' || length == VFS_PATH_MAX)
    {
        return VFS_ERROR_BAD_PATH;
    }

    return vfs_root != 0 && vfs_root->find(path, node) ? 0 : VFS_ERROR_NOT_FOUND;
}

int vfs_stat(const char* path, vfs_stat_t* stat)
{
    vfs_node_t node;
    int error = vfs_lookup(path, &node);

    if (error == 0)
    {
        stat->size = node.size;
        stat->type = node.directory ? VFS_TYPE_DIRECTORY : VFS_TYPE_FILE;
    }

    return error;
}

/* Puts a new open file for `node` in a free slot. The table is locked. */
static int vfs_add(vfs_files_t* files, const vfs_node_t* node)
{
    int handle = 0;

    while (handle < VFS_MAX_OPEN && files->open[handle] != 0)
    {
        ++handle;
    }

    if (handle == VFS_MAX_OPEN)
    {
        return VFS_ERROR_TOO_MANY_OPEN;
    }

    uint32_t cursor_size = node->directory ? vfs_root->cursor_size : 0;
    vfs_file_t* file = (vfs_file_t*)kmalloc(sizeof(vfs_file_t) + cursor_size);

    if (file == 0)
    {
        return VFS_ERROR_NO_MEMORY;
    }

    file->node = *node;
    file->offset = 0;

    if (node->directory && !vfs_root->dir_open(node, file->cursor))
    {
        kfree(file);
        return VFS_ERROR_IO;
    }

    files->open[handle] = file;

    return handle;
}

int vfs_open(vfs_files_t* files, const char* path)
{
    vfs_node_t node;
    int result = vfs_lookup(path, &node);

    if (result == 0)
    {
        mutex_lock(&files->lock);
        result = vfs_add(files, &node);
        mutex_unlock(&files->lock);
    }

    return result;
}

/* The open file behind a handle, or 0. The table is locked. */
static vfs_file_t* vfs_file(const vfs_files_t* files, int handle)
{
    return handle >= 0 && handle < VFS_MAX_OPEN ? files->open[handle] : 0;
}

int32_t vfs_read(vfs_files_t* files, int handle, void* buffer, uint32_t size)
{
    int32_t result = VFS_ERROR_BAD_HANDLE;

    mutex_lock(&files->lock);

    vfs_file_t* file = vfs_file(files, handle);

    if (file != 0 && file->node.directory)
    {
        result = VFS_ERROR_IS_DIRECTORY;
    }
    else if (file != 0)
    {
        result = vfs_root->read(&file->node, file->offset, buffer, size);

        if (result >= 0)
        {
            file->offset += (uint32_t)result;
        }
        else
        {
            result = VFS_ERROR_IO;
        }
    }

    mutex_unlock(&files->lock);

    return result;
}

int vfs_read_dir(vfs_files_t* files, int handle, vfs_dir_entry_t* entry)
{
    int result = VFS_ERROR_BAD_HANDLE;

    mutex_lock(&files->lock);

    vfs_file_t* file = vfs_file(files, handle);

    if (file != 0 && !file->node.directory)
    {
        result = VFS_ERROR_NOT_DIRECTORY;
    }
    else if (file != 0)
    {
        result = vfs_root->dir_next(file->cursor, entry);

        if (result < 0)
        {
            result = VFS_ERROR_IO;
        }
    }

    mutex_unlock(&files->lock);

    return result;
}

int vfs_close(vfs_files_t* files, int handle)
{
    mutex_lock(&files->lock);

    vfs_file_t* file = vfs_file(files, handle);

    if (file != 0)
    {
        kfree(file);
        files->open[handle] = 0;
    }

    mutex_unlock(&files->lock);

    return file != 0 ? 0 : VFS_ERROR_BAD_HANDLE;
}

void vfs_close_all(vfs_files_t* files)
{
    for (int handle = 0; handle < VFS_MAX_OPEN; ++handle)
    {
        kfree(files->open[handle]);
        files->open[handle] = 0;
    }
}
