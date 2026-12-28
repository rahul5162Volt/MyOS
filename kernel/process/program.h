#ifndef PROGRAM_H
#define PROGRAM_H

/*
 * Programs on disk: statically linked 32-bit ELF executables, each
 * loaded into a new process of its own and run in ring 3. See user/
 * for how one is built.
 */

#include <stdint.h>

#include "process.h"

#define PROGRAM_FILE_MAX   0x00100000u /* 1 MiB */
#define PROGRAM_MEMORY_MAX 0x01000000u /* 16 MiB for all loaded segments */

/* The stack sits just under the kernel, with an unmapped page above it. */
#define PROGRAM_STACK_TOP  0xBFFFF000u
#define PROGRAM_STACK_SIZE 0x00010000u /* 64 KiB */

/* Errors, besides the VFS_ERROR_* values for the file itself. */
#define PROGRAM_ERROR_NOT_PROGRAM (-100) /* not an ELF program this kernel runs */
#define PROGRAM_ERROR_NO_MEMORY   (-101)

/*
 * Maps and fills the segments of the ELF file held in `image` and
 * writes its entry address. Returns 0 or a PROGRAM_ERROR_* value;
 * after an error the process holds a partial program and is only good
 * for process_wait().
 */
int program_load(process_t* process, const void* image, uint32_t size, uint32_t* entry);

/*
 * Starts the program at `path` in a new process, which the caller must
 * process_wait() for. Returns 0, or an error and no process.
 */
int program_start(const char* path, process_t** process);

#endif
