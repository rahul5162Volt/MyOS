#ifndef PROGRAM_H
#define PROGRAM_H

/*
 * Programs on disk: statically linked 32-bit ELF executables, each
 * loaded into a new process of its own and run in ring 3. See user/
 * for how one is built.
 */

#include <stdint.h>

#include "process.h"
#include "syscall/syscall_numbers.h" /* PROGRAM_ERROR_*, argument limits */

#define PROGRAM_FILE_MAX   0x00100000u /* 1 MiB */
#define PROGRAM_MEMORY_MAX 0x01000000u /* 16 MiB for all loaded segments */

/* The stack sits just under the kernel, with an unmapped page above it. */
#define PROGRAM_STACK_TOP  0xBFFFF000u
#define PROGRAM_STACK_SIZE 0x00010000u /* 64 KiB */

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
 * Errors are PROGRAM_ERROR_*, or VFS_ERROR_* for the file itself.
 */
int program_start(const char* path, process_t** process);

/*
 * The same with arguments for main(): `count` strings, one after another
 * in `arguments`, `size` bytes with their closing 0s. The first is the
 * program's name.
 */
int program_start_args(const char* path, const char* arguments, uint32_t count, uint32_t size,
                       process_t** process);

#endif
