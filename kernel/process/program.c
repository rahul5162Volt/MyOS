#include "program.h"

#include "elf.h"
#include "heap.h"
#include "memory.h"
#include "paging.h"
#include "string.h"
#include "vfs.h"

#define PROGRAM_SEGMENTS_MAX 16
/* Segments end here at the latest, leaving a gap below the stack. */
#define PROGRAM_SEGMENTS_END (PROGRAM_STACK_TOP - PROGRAM_STACK_SIZE - MEMORY_PAGE_SIZE)

static int program_header_valid(const elf_header_t* header, uint32_t size)
{
    return memcmp(header->magic, ELF_MAGIC, sizeof(header->magic)) == 0 &&
           header->file_class == ELF_CLASS_32 && header->data == ELF_DATA_LITTLE &&
           header->ident_version == ELF_VERSION && header->version == ELF_VERSION &&
           header->type == ELF_TYPE_EXEC && header->machine == ELF_MACHINE_386 &&
           header->program_entry_size == sizeof(elf_segment_t) && header->program_count != 0 &&
           header->program_count <= PROGRAM_SEGMENTS_MAX &&
           (uint64_t)header->program_offset +
                   (uint32_t)header->program_count * sizeof(elf_segment_t) <=
               size;
}

/* Whether a loadable segment lies inside the file and the space for programs. */
static int program_segment_valid(const elf_segment_t* segment, uint32_t size)
{
    return segment->file_size <= segment->memory_size &&
           (uint64_t)segment->offset + segment->file_size <= size &&
           segment->virtual_address >= MEMORY_PAGE_SIZE &&
           (uint64_t)segment->virtual_address + segment->memory_size <= PROGRAM_SEGMENTS_END;
}

int program_load(process_t* process, const void* image, uint32_t size, uint32_t* entry)
{
    const uint8_t* bytes = (const uint8_t*)image;
    elf_header_t header;
    uint32_t total = 0;
    int entry_loaded = 0;

    if (size < sizeof(header))
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    memcpy(&header, bytes, sizeof(header));

    if (!program_header_valid(&header, size))
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    for (uint32_t i = 0; i < header.program_count; ++i)
    {
        elf_segment_t segment;

        memcpy(&segment, bytes + header.program_offset + i * sizeof(segment), sizeof(segment));

        /* There is no dynamic linker to finish such a program. */
        if (segment.type == ELF_SEGMENT_DYNAMIC || segment.type == ELF_SEGMENT_INTERP)
        {
            return PROGRAM_ERROR_NOT_PROGRAM;
        }

        if (segment.type != ELF_SEGMENT_LOAD || segment.memory_size == 0)
        {
            continue;
        }

        if (!program_segment_valid(&segment, size) ||
            segment.memory_size > PROGRAM_MEMORY_MAX - total)
        {
            return PROGRAM_ERROR_NOT_PROGRAM;
        }

        total += segment.memory_size;

        /* Whole pages: two segments must not share one. */
        uint32_t start = segment.virtual_address & ~(uint32_t)(MEMORY_PAGE_SIZE - 1);
        uint32_t length = segment.virtual_address - start + segment.memory_size;
        uint32_t flags = (segment.flags & ELF_FLAG_WRITE) != 0 ? PAGE_WRITABLE : 0;

        /* The pages arrive zeroed, which covers what the file doesn't fill. */
        if (!process_map_memory(process, start, length, flags) ||
            !process_write_memory(process, segment.virtual_address, bytes + segment.offset,
                                  segment.file_size))
        {
            return PROGRAM_ERROR_NO_MEMORY;
        }

        if (header.entry >= segment.virtual_address &&
            header.entry - segment.virtual_address < segment.memory_size)
        {
            entry_loaded = 1;
        }
    }

    if (!entry_loaded)
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    *entry = header.entry;

    return 0;
}

/* Reads the whole file into a new heap block. */
static int program_read(const char* path, uint8_t** image, uint32_t* size)
{
    vfs_stat_t stat;
    vfs_files_t files = {0};
    int result = vfs_stat(path, &stat);

    if (result != 0)
    {
        return result;
    }

    if (stat.type != VFS_TYPE_FILE || stat.size == 0 || stat.size > PROGRAM_FILE_MAX)
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    uint8_t* data = (uint8_t*)kmalloc(stat.size);

    if (data == 0)
    {
        return PROGRAM_ERROR_NO_MEMORY;
    }

    int handle = vfs_open(&files, path);
    uint32_t done = 0;
    int32_t count = handle;

    while (handle >= 0 && done < stat.size &&
           (count = vfs_read(&files, handle, data + done, stat.size - done)) > 0)
    {
        done += (uint32_t)count;
    }

    vfs_close_all(&files);

    if (done != stat.size)
    {
        kfree(data);
        return count < 0 ? (int)count : VFS_ERROR_IO;
    }

    *image = data;
    *size = stat.size;

    return 0;
}

/*
 * Puts the arguments at the top of the stack, as crt0 expects them:
 * from the stack pointer up, the count, the pointers, a 0, the strings.
 * Returns the stack pointer, or 0.
 */
static uint32_t program_push_arguments(process_t* process, const char* arguments, uint32_t count,
                                       uint32_t size)
{
    uint32_t words[PROGRAM_ARGUMENTS_MAX + 2];
    uint32_t strings = PROGRAM_STACK_TOP - size;
    uint32_t offset = 0;

    words[0] = count;

    for (uint32_t i = 0; i < count; ++i)
    {
        words[i + 1] = strings + offset;
        offset += (uint32_t)strlen(arguments + offset) + 1;
    }

    words[count + 1] = 0;

    uint32_t bytes = (count + 2) * sizeof(uint32_t);
    uint32_t stack = (strings & ~3u) - bytes;

    if (!process_write_memory(process, strings, arguments, size) ||
        !process_write_memory(process, stack, words, bytes))
    {
        return 0;
    }

    return stack;
}

int program_start_args(const char* path, const char* arguments, uint32_t count, uint32_t size,
                       process_t** process)
{
    uint8_t* image = 0;
    uint32_t image_size = 0;
    uint32_t entry = 0;
    uint32_t stack = 0;

#ifdef MYOS_NO_USER_PROGRAMS
    /* The 64-bit kernel can't enter user mode yet (#100). */
    return VFS_ERROR_NOT_FOUND;
#endif

    if (count > PROGRAM_ARGUMENTS_MAX || size > PROGRAM_ARGUMENT_BYTES_MAX)
    {
        return PROGRAM_ERROR_ARGUMENTS;
    }

    int result = program_read(path, &image, &image_size);

    if (result != 0)
    {
        return result;
    }

    /* The process is named after the file, without its folders. */
    const char* name = path;

    for (const char* at = path; *at != '\0'; ++at)
    {
        if (*at == '/')
        {
            name = at + 1;
        }
    }

    process_t* created = process_create(name);

    result =
        created != 0 ? program_load(created, image, image_size, &entry) : PROGRAM_ERROR_NO_MEMORY;
    kfree(image);

    if (result == 0 && (!process_map_memory(created, PROGRAM_STACK_TOP - PROGRAM_STACK_SIZE,
                                            PROGRAM_STACK_SIZE, PAGE_WRITABLE) ||
                        (stack = program_push_arguments(created, arguments, count, size)) == 0 ||
                        !process_start_user_thread(created, name, entry, stack)))
    {
        result = PROGRAM_ERROR_NO_MEMORY;
    }

    if (result != 0)
    {
        process_wait(created, 0); /* no thread yet, so this only frees it */
        return result;
    }

    *process = created;

    return 0;
}

int program_start(const char* path, process_t** process)
{
    return program_start_args(path, path, 1, (uint32_t)strlen(path) + 1, process);
}
