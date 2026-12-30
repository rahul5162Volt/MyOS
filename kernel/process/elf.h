#ifndef ELF_H
#define ELF_H

/* The parts of the ELF formats the program loader reads. */

#include <stdint.h>

#define ELF_MAGIC "\177ELF"

#define ELF_CLASS_32        1
#define ELF_DATA_LITTLE     1
#define ELF_VERSION         1
#define ELF_TYPE_EXEC       2
#define ELF_MACHINE_386     3
#define ELF_CLASS_64        2
#define ELF_MACHINE_X86_64  62
#define ELF_SEGMENT_LOAD    1
#define ELF_SEGMENT_DYNAMIC 2
#define ELF_SEGMENT_INTERP  3
#define ELF_FLAG_WRITE      2

typedef struct
{
    uint8_t magic[4];
    uint8_t file_class;
    uint8_t data;
    uint8_t ident_version;
    uint8_t ident_padding[9];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint32_t entry;
    uint32_t program_offset;
    uint32_t section_offset;
    uint32_t flags;
    uint16_t header_size;
    uint16_t program_entry_size;
    uint16_t program_count;
    uint16_t section_entry_size;
    uint16_t section_count;
    uint16_t section_names;
} elf_header_t;

typedef struct
{
    uint32_t type;
    uint32_t offset;
    uint32_t virtual_address;
    uint32_t physical_address;
    uint32_t file_size;
    uint32_t memory_size;
    uint32_t flags;
    uint32_t align;
} elf_segment_t;

typedef struct
{
    uint8_t magic[4];
    uint8_t file_class;
    uint8_t data;
    uint8_t ident_version;
    uint8_t ident_padding[9];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint64_t entry;
    uint64_t program_offset;
    uint64_t section_offset;
    uint32_t flags;
    uint16_t header_size;
    uint16_t program_entry_size;
    uint16_t program_count;
    uint16_t section_entry_size;
    uint16_t section_count;
    uint16_t section_names;
} elf64_header_t;

typedef struct
{
    uint32_t type;
    uint32_t flags;
    uint64_t offset;
    uint64_t virtual_address;
    uint64_t physical_address;
    uint64_t file_size;
    uint64_t memory_size;
    uint64_t align;
} elf64_segment_t;

_Static_assert(sizeof(elf64_header_t) == 64, "ELF64 header layout");
_Static_assert(sizeof(elf64_segment_t) == 56, "ELF64 program header layout");
_Static_assert(sizeof(elf_header_t) == 52, "ELF header layout");
_Static_assert(sizeof(elf_segment_t) == 32, "ELF program header layout");

#endif
