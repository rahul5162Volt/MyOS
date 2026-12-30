#include "program.h"

#include "elf.h"
#include "heap.h"
#include "memory.h"
#include "paging.h"
#include "string.h"
#include "vfs.h"
#include "vm_layout.h"

#define PROGRAM_SEGMENTS_MAX 16

/* What the loader needs of a file header, whichever of the two it is. */
typedef struct
{
    uint64_t entry;
    uint64_t table; /* offset of the program headers */
    uint32_t count;
    int wide; /* 64-bit */
} program_header_t;

typedef struct
{
    uint32_t type;
    uint32_t flags;
    uint64_t offset;
    uint64_t address;
    uint64_t file_size;
    uint64_t memory_size;
} program_segment_t;

/* Segments end here at the latest, leaving a gap below the stack. */
static uintptr_t program_segments_end(int wide)
{
    uintptr_t top = wide ? (uintptr_t)PROGRAM_STACK_TOP_WIDE : PROGRAM_STACK_TOP;

    return top - PROGRAM_STACK_SIZE - MEMORY_PAGE_SIZE;
}

static uint32_t program_entry_size(int wide)
{
    return wide ? sizeof(elf64_segment_t) : sizeof(elf_segment_t);
}

/* Reads the file header. Returns 0 or a PROGRAM_ERROR_* value. */
static int program_read_header(const uint8_t* bytes, uint32_t size, program_header_t* header)
{
    elf_header_t narrow;
    elf64_header_t wide;

    if (size < sizeof(narrow))
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    /* The first 24 bytes are the same in both. */
    memcpy(&narrow, bytes, sizeof(narrow));

    if (memcmp(narrow.magic, ELF_MAGIC, sizeof(narrow.magic)) != 0 ||
        narrow.data != ELF_DATA_LITTLE || narrow.ident_version != ELF_VERSION ||
        narrow.version != ELF_VERSION || narrow.type != ELF_TYPE_EXEC)
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    uint32_t entry_size;

    if (narrow.file_class == ELF_CLASS_32 && narrow.machine == ELF_MACHINE_386)
    {
        *header = (program_header_t){narrow.entry, narrow.program_offset, narrow.program_count, 0};
        entry_size = narrow.program_entry_size;
    }
    else if (narrow.file_class == ELF_CLASS_64 && narrow.machine == ELF_MACHINE_X86_64 &&
             size >= sizeof(wide))
    {
        if (!ARCH_RUNS_64BIT_PROGRAMS)
        {
            return PROGRAM_ERROR_64BIT;
        }

        memcpy(&wide, bytes, sizeof(wide));
        *header = (program_header_t){wide.entry, wide.program_offset, wide.program_count, 1};
        entry_size = wide.program_entry_size;
    }
    else
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    if (entry_size != program_entry_size(header->wide) || header->count == 0 ||
        header->count > PROGRAM_SEGMENTS_MAX || header->table > size ||
        header->count * entry_size > size - header->table)
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    return 0;
}

static program_segment_t program_read_segment(const uint8_t* bytes, const program_header_t* header,
                                              uint32_t index)
{
    const uint8_t* at = bytes + (uint32_t)header->table + index * program_entry_size(header->wide);

    if (header->wide)
    {
        elf64_segment_t wide;

        memcpy(&wide, at, sizeof(wide));

        return (program_segment_t){wide.type,      wide.flags,
                                   wide.offset,    wide.virtual_address,
                                   wide.file_size, wide.memory_size};
    }

    elf_segment_t narrow;

    memcpy(&narrow, at, sizeof(narrow));

    return (program_segment_t){narrow.type,      narrow.flags,
                               narrow.offset,    narrow.virtual_address,
                               narrow.file_size, narrow.memory_size};
}

/* Whether a loadable segment lies inside the file and the space for programs. */
static int program_segment_valid(const program_segment_t* segment, uint32_t size, int wide)
{
    uint64_t end = program_segments_end(wide);

    return segment->file_size <= segment->memory_size && segment->offset <= size &&
           segment->file_size <= size - segment->offset && segment->address >= MEMORY_PAGE_SIZE &&
           segment->address <= end && segment->memory_size <= end - segment->address;
}

int program_load(process_t* process, const void* image, uint32_t size, uintptr_t* entry)
{
    const uint8_t* bytes = (const uint8_t*)image;
    program_header_t header;
    uint32_t total = 0;
    int entry_loaded = 0;
    int result = program_read_header(bytes, size, &header);

    if (result != 0)
    {
        return result;
    }

    for (uint32_t i = 0; i < header.count; ++i)
    {
        program_segment_t segment = program_read_segment(bytes, &header, i);

        /* There is no dynamic linker to finish such a program. */
        if (segment.type == ELF_SEGMENT_DYNAMIC || segment.type == ELF_SEGMENT_INTERP)
        {
            return PROGRAM_ERROR_NOT_PROGRAM;
        }

        if (segment.type != ELF_SEGMENT_LOAD || segment.memory_size == 0)
        {
            continue;
        }

        if (!program_segment_valid(&segment, size, header.wide) ||
            segment.memory_size > PROGRAM_MEMORY_MAX - total)
        {
            return PROGRAM_ERROR_NOT_PROGRAM;
        }

        total += (uint32_t)segment.memory_size;

        /* Whole pages: two segments must not share one. */
        uintptr_t address = (uintptr_t)segment.address;
        uintptr_t start = address & ~(uintptr_t)(MEMORY_PAGE_SIZE - 1);
        uint32_t length = (uint32_t)(address - start + segment.memory_size);
        uint32_t flags = (segment.flags & ELF_FLAG_WRITE) != 0 ? PAGE_WRITABLE : 0;

        /* The pages arrive zeroed, which covers what the file doesn't fill. */
        if (!process_map_memory(process, start, length, flags) ||
            !process_write_memory(process, address, bytes + (uint32_t)segment.offset,
                                  (uint32_t)segment.file_size))
        {
            return PROGRAM_ERROR_NO_MEMORY;
        }

        if (header.entry >= segment.address && header.entry - segment.address < segment.memory_size)
        {
            entry_loaded = 1;
        }
    }

    if (!entry_loaded)
    {
        return PROGRAM_ERROR_NOT_PROGRAM;
    }

    process->wide = header.wide;
    *entry = (uintptr_t)header.entry;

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
 * Each of the first three is as wide as the program's pointers.
 * Returns the stack pointer, or 0.
 */
static uintptr_t program_push_arguments(process_t* process, uintptr_t top, const char* arguments,
                                        uint32_t count, uint32_t size)
{
    uint64_t words[PROGRAM_ARGUMENTS_MAX + 2];
    uint32_t word = process->wide ? sizeof(uint64_t) : sizeof(uint32_t);
    uintptr_t strings = top - size;
    uint32_t offset = 0;

    words[0] = count;

    for (uint32_t i = 0; i < count; ++i)
    {
        words[i + 1] = strings + offset;
        offset += (uint32_t)strlen(arguments + offset) + 1;
    }

    words[count + 1] = 0;

    uint32_t bytes = (count + 2) * word;
    uintptr_t stack = (strings - bytes) & ~(uintptr_t)(process->wide ? 15 : 3);

    for (uint32_t i = 0; i < count + 2; ++i)
    {
        /* Little-endian: a narrow word is the low half. */
        if (!process_write_memory(process, stack + i * word, &words[i], word))
        {
            return 0;
        }
    }

    return process_write_memory(process, strings, arguments, size) ? stack : 0;
}

/*
 * The boot volume has two builds of each program: 32-bit ones in /bin,
 * 64-bit ones in /bin64. A 64-bit kernel runs the second when it asks for
 * the first and there is one. `buffer` holds that name.
 */
static const char* program_file(const char* path, char* buffer, uint32_t capacity)
{
    static const char folder[] = "/bin/";
    static const char wide[] = "/bin64/";
    vfs_stat_t stat;

    if (!ARCH_RUNS_64BIT_PROGRAMS || strncmp(path, folder, sizeof(folder) - 1) != 0)
    {
        return path;
    }

    size_t used = strlcpy(buffer, wide, capacity);

    if (strlcpy(&buffer[used], &path[sizeof(folder) - 1], capacity - used) >= capacity - used)
    {
        return path;
    }

    return vfs_stat(buffer, &stat) == 0 ? buffer : path;
}

int program_start_args(const char* path, const char* arguments, uint32_t count, uint32_t size,
                       process_t** process)
{
    uint8_t* image = 0;
    uint32_t image_size = 0;
    uintptr_t entry = 0;
    uintptr_t stack = 0;
    uintptr_t top = 0;

    if (count > PROGRAM_ARGUMENTS_MAX || size > PROGRAM_ARGUMENT_BYTES_MAX)
    {
        return PROGRAM_ERROR_ARGUMENTS;
    }

    char wide_path[64];
    int result =
        program_read(program_file(path, wide_path, sizeof(wide_path)), &image, &image_size);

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

    if (result == 0)
    {
        top = created->wide ? (uintptr_t)PROGRAM_STACK_TOP_WIDE : PROGRAM_STACK_TOP;

        if (!process_map_memory(created, top - PROGRAM_STACK_SIZE, PROGRAM_STACK_SIZE,
                                PAGE_WRITABLE) ||
            (stack = program_push_arguments(created, top, arguments, count, size)) == 0 ||
            !process_start_user_thread(created, name, entry, stack))
        {
            result = PROGRAM_ERROR_NO_MEMORY;
        }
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
