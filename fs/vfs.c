#include "vfs.h"

#include "boot_disk.h"

#include "cpu/cpu.h"
#include "heap.h"
#include "sync/sync.h"
#include "vfs_fat.h"

struct vfs_file
{
    vfs_node_t node;
    uint32_t offset; /* files: where the next read starts */
    int writable;
    vfs_file_t* next;             /* in the list of everything open */
    _Alignas(8) uint8_t cursor[]; /* directories: the filesystem's position */
};

/* The volume at "/", or 0. */
static const vfs_filesystem_t* vfs_root;

/* One lock for the tables and the volume: a write changes what other calls read. */
static mutex_t vfs_lock;

/*
 * Everything open in any process. Changed with interrupts off as well,
 * so that vfs_close_all never has to wait for the lock.
 */
static vfs_file_t* vfs_open_files;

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

int vfs_mount_boot(void)
{
    block_device_t* disk = boot_disk_find();

    return disk != 0 && vfs_mount(disk);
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

    mutex_lock(&vfs_lock);

    int error = vfs_lookup(path, &node);

    mutex_unlock(&vfs_lock);

    if (error == 0)
    {
        stat->size = node.size;
        stat->type = node.directory ? VFS_TYPE_DIRECTORY : VFS_TYPE_FILE;
    }

    return error;
}

/* The first free handle, or VFS_ERROR_TOO_MANY_OPEN. */
static int vfs_free_handle(const vfs_files_t* files)
{
    for (int handle = 0; handle < VFS_MAX_OPEN; ++handle)
    {
        if (files->open[handle] == 0)
        {
            return handle;
        }
    }

    return VFS_ERROR_TOO_MANY_OPEN;
}

/* Fills a free slot with `file`. */
static void vfs_add(vfs_files_t* files, int handle, vfs_file_t* file, const vfs_node_t* node)
{
    file->node = *node;
    file->offset = 0;
    files->open[handle] = file;

    uint32_t flags = cpu_irq_save();

    file->next = vfs_open_files;
    vfs_open_files = file;
    cpu_irq_restore(flags);
}

static int vfs_open_locked(vfs_files_t* files, const char* path)
{
    vfs_node_t node;
    int error = vfs_lookup(path, &node);

    if (error != 0)
    {
        return error;
    }

    int handle = vfs_free_handle(files);

    if (handle < 0)
    {
        return handle;
    }

    uint32_t cursor_size = node.directory ? vfs_root->cursor_size : 0;
    vfs_file_t* file = (vfs_file_t*)kmalloc(sizeof(vfs_file_t) + cursor_size);

    if (file == 0)
    {
        return VFS_ERROR_NO_MEMORY;
    }

    if (node.directory && !vfs_root->dir_open(&node, file->cursor))
    {
        kfree(file);
        return VFS_ERROR_IO;
    }

    file->writable = 0;
    vfs_add(files, handle, file, &node);

    return handle;
}

int vfs_open(vfs_files_t* files, const char* path)
{
    mutex_lock(&vfs_lock);

    int result = vfs_open_locked(files, path);

    mutex_unlock(&vfs_lock);

    return result;
}

/* Whether any process has this file open. */
static int vfs_in_use(const vfs_node_t* node)
{
    uint32_t flags = cpu_irq_save();
    const vfs_file_t* file = vfs_open_files;

    while (file != 0 && (file->node.entry_sector != node->entry_sector ||
                         file->node.entry_offset != node->entry_offset))
    {
        file = file->next;
    }

    cpu_irq_restore(flags);

    return file != 0;
}

static int vfs_create_locked(vfs_files_t* files, const char* path)
{
    vfs_node_t node;
    int error = vfs_lookup(path, &node);

    if (error == VFS_ERROR_BAD_PATH || vfs_root == 0)
    {
        return error;
    }

    if (error == 0 && !node.directory && vfs_in_use(&node))
    {
        return VFS_ERROR_BUSY;
    }

    /* Everything that can fail comes before the old contents are lost. */
    int handle = vfs_free_handle(files);

    if (handle < 0)
    {
        return handle;
    }

    vfs_file_t* file = (vfs_file_t*)kmalloc(sizeof(vfs_file_t));

    if (file == 0)
    {
        return VFS_ERROR_NO_MEMORY;
    }

    error = vfs_root->create(path, &node);

    if (error != 0)
    {
        kfree(file);
        return error;
    }

    file->writable = 1;
    vfs_add(files, handle, file, &node);

    return handle;
}

int vfs_create(vfs_files_t* files, const char* path)
{
    mutex_lock(&vfs_lock);

    int result = vfs_create_locked(files, path);

    mutex_unlock(&vfs_lock);

    return result;
}

int vfs_delete(const char* path)
{
    vfs_node_t node;

    mutex_lock(&vfs_lock);

    int result = vfs_lookup(path, &node);

    if (result == 0)
    {
        result = !node.directory && vfs_in_use(&node) ? VFS_ERROR_BUSY : vfs_root->remove(path);
    }

    mutex_unlock(&vfs_lock);

    return result;
}

int vfs_mkdir(const char* path)
{
    vfs_node_t node;

    mutex_lock(&vfs_lock);

    int result = vfs_lookup(path, &node);

    if (result == 0)
    {
        result = VFS_ERROR_EXISTS;
    }
    else if (result == VFS_ERROR_NOT_FOUND && vfs_root != 0)
    {
        result = vfs_root->mkdir(path);
    }

    mutex_unlock(&vfs_lock);

    return result;
}

int vfs_rename(const char* from, const char* to)
{
    vfs_node_t node;
    vfs_node_t target;

    mutex_lock(&vfs_lock);

    int result = vfs_lookup(from, &node);

    if (result == 0 && vfs_lookup(to, &target) == VFS_ERROR_BAD_PATH)
    {
        result = VFS_ERROR_BAD_PATH;
    }
    else if (result == 0)
    {
        result = vfs_in_use(&node) ? VFS_ERROR_BUSY : vfs_root->rename(from, to);
    }

    mutex_unlock(&vfs_lock);

    return result;
}

/* The open file behind a handle, or 0. */
static vfs_file_t* vfs_file(const vfs_files_t* files, int handle)
{
    return handle >= 0 && handle < VFS_MAX_OPEN ? files->open[handle] : 0;
}

int32_t vfs_read(vfs_files_t* files, int handle, void* buffer, uint32_t size)
{
    int32_t result = VFS_ERROR_BAD_HANDLE;

    mutex_lock(&vfs_lock);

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

    mutex_unlock(&vfs_lock);

    return result;
}

int32_t vfs_write(vfs_files_t* files, int handle, const void* buffer, uint32_t size)
{
    int32_t result = VFS_ERROR_BAD_HANDLE;

    mutex_lock(&vfs_lock);

    vfs_file_t* file = vfs_file(files, handle);

    if (file != 0 && !file->writable)
    {
        result = file->node.directory ? VFS_ERROR_IS_DIRECTORY : VFS_ERROR_NOT_WRITABLE;
    }
    else if (file != 0)
    {
        result = vfs_root->append(&file->node, buffer, size);
        file->offset = file->node.size;
    }

    mutex_unlock(&vfs_lock);

    return result;
}

int vfs_read_dir(vfs_files_t* files, int handle, vfs_dir_entry_t* entry)
{
    int result = VFS_ERROR_BAD_HANDLE;

    mutex_lock(&vfs_lock);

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

    mutex_unlock(&vfs_lock);

    return result;
}

/* Frees the file in a slot, if there is one. */
static int vfs_release(vfs_files_t* files, int handle)
{
    vfs_file_t* file = vfs_file(files, handle);

    if (file == 0)
    {
        return VFS_ERROR_BAD_HANDLE;
    }

    uint32_t flags = cpu_irq_save();
    vfs_file_t** link = &vfs_open_files;

    while (*link != file)
    {
        link = &(*link)->next;
    }

    *link = file->next;
    cpu_irq_restore(flags);
    kfree(file);
    files->open[handle] = 0;

    return 0;
}

int vfs_close(vfs_files_t* files, int handle)
{
    mutex_lock(&vfs_lock);

    int result = vfs_release(files, handle);

    mutex_unlock(&vfs_lock);

    return result;
}

void vfs_close_all(vfs_files_t* files)
{
    for (int handle = 0; handle < VFS_MAX_OPEN; ++handle)
    {
        vfs_release(files, handle);
    }
}
