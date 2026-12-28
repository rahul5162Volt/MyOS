#ifndef SYSCALL_NUMBERS_H
#define SYSCALL_NUMBERS_H

/*
 * The system call interface programs see. A program puts the call
 * number in eax and up to three arguments in ebx, ecx and edx (rbx, rcx
 * and rdx in a 64-bit program), then runs `int 0x80`. The result comes
 * back in eax; every other register is unchanged. Negative results are
 * errors. The structs below are the same for both kinds of program; only
 * pointers, and so argv arrays, differ in size.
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

/*
 * (path, argv, int* exit_code): runs the program and waits for it to
 * end. argv is a 0-terminated array of strings, the program's name
 * first. Returns 0 with its exit code written (PROCESS_FAULTED() tells a
 * crash), or a VFS_ERROR_* or PROGRAM_ERROR_* value if it never ran.
 */
#define SYSCALL_RUN 17
/* (index, process_info_t*): 1, or 0 past the last process. */
#define SYSCALL_PROCESS_INFO 18
#define SYSCALL_MEMORY_INFO  19 /* (memory_info_t*): 0 */
#define SYSCALL_CLEAR        20 /* (): empties the console; 0 */
#define SYSCALL_REBOOT       21 /* (): restarts the computer */

/*
 * The screen. A position is SCREEN_POINT(x, y) in pixels and a size
 * SCREEN_POINT(width, height); what falls outside is cut off. Colors
 * are 0x00RRGGBB.
 */
#define SYSCALL_DRAW_RECT 22 /* (position, size, color): fills; 0 */
/* (position, text, color | scale << 24): scale 1 or 2; 0 */
#define SYSCALL_DRAW_TEXT 23
/* (milliseconds): the next key event, or 0 if none came in that time */
#define SYSCALL_WAIT_KEY    24
#define SYSCALL_SYSTEM_INFO 25 /* (system_info_t*): 0 */

/*
 * (screen_map_t*): gives the caller the screen, for a display server.
 * The pixels appear at SYSCALL_SCREEN_BASE, and until the program ends
 * nothing else draws: not the kernel's screens and not other programs.
 * Returns 0, SYSCALL_ERROR_BUSY if another program has the screen,
 * SYSCALL_ERROR_NO_SCREEN or SYSCALL_ERROR_NO_MEMORY. The screen is not
 * ordinary memory: passing it to a system call is a bad pointer.
 */
#define SYSCALL_SCREEN_MAP 26

#define SYSCALL_SCREEN_BASE 0x20000000

/*
 * (mouse_info_t*, milliseconds): waits up to that long for the mouse to
 * move or a button to change. Returns 1 if it did, else 0; either way
 * the struct says where the pointer is and what is held. Taking the
 * screen throws away what the mouse did before.
 */
#define SYSCALL_WAIT_MOUSE 27

/*
 * Windows that programs run in, for a display server. A program in a
 * window, and every program it starts, is unaware of the screen and the
 * keyboard: what it prints and draws is queued for the window's owner as
 * window_event_t, its keys are those the owner sends, and
 * SYSCALL_SYSTEM_INFO gives the window's size as the screen's.
 */
/*
 * (path, argv, size): runs the program in a new window of
 * SCREEN_POINT(width, height), without waiting. Returns the window's id
 * (above 0), a SYSCALL_RUN error, or SYSCALL_ERROR_BUSY if there are no
 * more windows.
 */
#define SYSCALL_WINDOW_START 28
/*
 * (id, window_event_t*): 1 with the next output, 0 if there is none yet,
 * or SYSCALL_WINDOW_ENDED once the program has ended and all of it has
 * been read, which also frees the window.
 */
#define SYSCALL_WINDOW_READ 29
#define SYSCALL_WINDOW_KEY  30 /* (id, key event): 1, or 0 if not taken */
/* (id): its programs end at their next system call; 1, or 0 */
#define SYSCALL_WINDOW_CLOSE 31

#define SYSCALL_WINDOW_ENDED (-105)

#define SYSCALL_MKDIR 32 /* (path): 0 */
/* (from, to): renames, or moves a file; a file that is open is refused. 0 */
#define SYSCALL_RENAME 33

/* The buttons of mouse_info_t. */
#define SYSCALL_MOUSE_LEFT   0x01
#define SYSCALL_MOUSE_RIGHT  0x02
#define SYSCALL_MOUSE_MIDDLE 0x04

#define SCREEN_POINT(x, y) (((uint32_t)(x) & 0xFFFF) | ((uint32_t)(y) << 16))

/* The text of one draw call, the closing 0 included; the rest is cut. */
#define SYSCALL_DRAW_TEXT_MAX 128

#define PROGRAM_ERROR_NOT_PROGRAM (-100) /* not an ELF program this kernel runs */
#define PROGRAM_ERROR_NO_MEMORY   (-101)
#define PROGRAM_ERROR_ARGUMENTS   (-102) /* too many or too long */
#define PROGRAM_ERROR_64BIT       (-106) /* a 64-bit program on the 32-bit kernel */

#define PROGRAM_ARGUMENTS_MAX      16  /* the name included */
#define PROGRAM_ARGUMENT_BYTES_MAX 512 /* all of them, closing 0s included */

/* An exit code below this means a CPU exception ended the program. */
#define PROCESS_FAULTED(exit_code) ((exit_code) <= -256)

#define PROCESS_INFO_NAME 32

typedef struct
{
    uint32_t pid;
    uint32_t threads;
    char name[PROCESS_INFO_NAME];
} process_info_t;

typedef struct
{
    uint32_t total_kb;
    uint32_t free_kb;
} memory_info_t;

typedef struct
{
    uint32_t screen_width;
    uint32_t screen_height;
    uint32_t threads;
} system_info_t;

/* 32-bit 0x00RRGGBB pixels; row y starts `y * pitch` bytes after `pixels`. */
typedef struct
{
    uint32_t pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
} screen_map_t;

typedef struct
{
    int32_t x; /* in screen pixels, always on the screen */
    int32_t y;
    uint32_t buttons; /* SYSCALL_MOUSE_* held down */
} mouse_info_t;

#define WINDOW_EVENT_PRINT 1 /* text, length bytes of it */
#define WINDOW_EVENT_CLEAR 2 /* the printed text is to be emptied */
#define WINDOW_EVENT_RECT  3 /* position, size, color: a filled rectangle */
#define WINDOW_EVENT_TEXT  4 /* position, color | scale << 24, text ending in 0 */

typedef struct
{
    uint16_t kind;
    uint16_t length;
    uint32_t position; /* SCREEN_POINT(x, y) from the window's corner */
    uint32_t size;
    uint32_t color;
    char text[SYSCALL_DRAW_TEXT_MAX];
} window_event_t;

#define SYSCALL_ERROR_NO_MEMORY (-8) /* same value as VFS_ERROR_NO_MEMORY */
#define SYSCALL_ERROR_NO_SCREEN (-103)
#define SYSCALL_ERROR_BUSY      (-104)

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
