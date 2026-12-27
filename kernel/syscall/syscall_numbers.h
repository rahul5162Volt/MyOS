#ifndef SYSCALL_NUMBERS_H
#define SYSCALL_NUMBERS_H

/*
 * The system call interface programs see. A program puts the call
 * number in eax and up to two arguments in ebx and ecx, then runs
 * `int 0x80`. The result comes back in eax; every other register is
 * unchanged. Negative results are errors.
 *
 * Numbers are part of the interface: add new ones at the end.
 */

#define SYSCALL_VECTOR 0x80

#define SYSCALL_EXIT    0   /* (code): ends the process; low 8 bits kept */
#define SYSCALL_WRITE   1   /* (text, length): bytes written */
#define SYSCALL_SLEEP   2   /* (milliseconds): 0 */
#define SYSCALL_GETPID  3   /* (): the caller's PID */
#define SYSCALL_YIELD   4   /* (): 0 */
#define SYSCALL_UPTIME  5   /* (): milliseconds since boot, mod 2^32 */

/* One write takes at most this much; write the rest with more calls. */
#define SYSCALL_WRITE_MAX 128

#define SYSCALL_ERROR_UNKNOWN_CALL  (-1)

/*
 * A pointer argument must be memory of the program's own. A bad one is
 * not an error code: the process ends, as after a page fault.
 */

#endif
