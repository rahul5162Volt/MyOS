#ifndef SYSCALL_NUMBERS_H
#define SYSCALL_NUMBERS_H

/*
 * The system call interface programs see. A program puts the call
 * number in eax and up to three arguments in ebx, ecx and edx, then
 * runs `int 0x80`. The result comes back in eax; every other register is
 * unchanged. Negative results are errors.
 *
 * Numbers are part of the interface: add new ones at the end.
 */

#include "vfs_abi.h"

#define SYSCALL_VECTOR 0x80

#define SYSCALL_EXIT     0 /* (code): ends the process; low 8 bits kept */
#define SYSCALL_WRITE    1 /* (text, length): bytes written */
#define SYSCALL_SLEEP    2 /* (milliseconds): 0 */
#define SYSCALL_GETPID   3 /* (): the caller's PID */
#define SYSCALL_YIELD    4 /* (): 0 */
#define SYSCALL_UPTIME   5 /* (): milliseconds since boot, mod 2^32 */
#define SYSCALL_READ_KEY 6 /* (): waits for a key event and returns it */
/*
 * (): the clock as seconds since 1970, unsigned, or 0 if it can't be
 * read. The clock has no time zone: local time gives local seconds.
 */
#define SYSCALL_TIME 7

/*
 * Files. Paths are absolute, such as "/docs/read me.txt". A negative
 * result is one of the VFS_ERROR_* values in vfs_abi.h.
 */
#define SYSCALL_OPEN     8  /* (path): a handle on a file or directory */
#define SYSCALL_READ     9  /* (handle, buffer, size): bytes read, 0 at the end */
#define SYSCALL_CLOSE    10 /* (handle): 0 */
#define SYSCALL_STAT     11 /* (path, vfs_stat_t*): 0 */
#define SYSCALL_READ_DIR 12 /* (handle, vfs_dir_entry_t*): 1, or 0 at the end */

/*
 * A handle from SYSCALL_CREATE writes at the end of its file. A file
 * that is open can't be created again or deleted.
 */
#define SYSCALL_CREATE     13 /* (path): a handle on a new or emptied file */
#define SYSCALL_FILE_WRITE 14 /* (handle, buffer, size): bytes written */
#define SYSCALL_DELETE     15 /* (path): 0 */

/*
 * (bytes): grows the heap, a zeroed writable area that starts at
 * SYSCALL_HEAP_BASE, and returns where it ended before; 0 bytes asks
 * without growing. Grows by whole pages, up to SYSCALL_HEAP_MAX.
 */
#define SYSCALL_SBRK 16

#define SYSCALL_HEAP_BASE 0x10000000
#define SYSCALL_HEAP_MAX  0x01000000 /* 16 MiB */

#define SYSCALL_ERROR_NO_MEMORY (-8) /* same value as VFS_ERROR_NO_MEMORY */

/* One file write takes at most this much; write the rest with more calls. */
#define SYSCALL_FILE_WRITE_MAX 2048

/* One read returns at most this much; read the rest with more calls. */
#define SYSCALL_READ_MAX 2048

/*
 * A key event is one value: the scancode (set 1, no release bit), the
 * KEY_* flags and the character, 0 if the key has none.
 */
#define KEY_EVENT_CODE(event)  ((event) & 0xFF)
#define KEY_EVENT_FLAGS(event) (((event) >> 8) & 0xFF)
#define KEY_EVENT_ASCII(event) (((event) >> 16) & 0xFF)

#define KEY_RELEASED  0x01 /* clear: pressed (or repeating) */
#define KEY_EXTENDED  0x02 /* arrows, right Ctrl and Alt, ... */
#define KEY_SHIFT     0x04
#define KEY_CTRL      0x08
#define KEY_ALT       0x10
#define KEY_CAPS_LOCK 0x20

/* One write takes at most this much; write the rest with more calls. */
#define SYSCALL_WRITE_MAX 128

#define SYSCALL_ERROR_UNKNOWN_CALL (-1)

/*
 * A pointer argument must be memory of the program's own. A bad one is
 * not an error code: the process ends, as after a page fault.
 */

#endif
