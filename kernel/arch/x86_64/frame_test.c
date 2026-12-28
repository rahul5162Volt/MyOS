/* A made-up frame, filled through its x86_64 field names. */
#include "arch_test.h"

#include "arch.h"
#include "string.h"

int test_arch_frames(void)
{
    exception_frame_t frame;

    memset(&frame, 0, sizeof(frame));
    frame.vector = 14;
    frame.rip = 0x00401000;
    frame.cs = 0x1B;
    frame.rax = 7;
    frame.rbx = 11;
    frame.rcx = 22;
    frame.rdx = 33;

    int read = arch_frame_vector(&frame) == 14 && arch_frame_instruction(&frame) == 0x00401000 &&
               arch_frame_from_user(&frame) && arch_syscall_number(&frame) == 7 &&
               arch_syscall_argument(&frame, 0) == 11 && arch_syscall_argument(&frame, 1) == 22 &&
               arch_syscall_argument(&frame, 2) == 33 && arch_syscall_argument(&frame, 3) == 0;

    frame.cs = 0x08;
    arch_syscall_set_result(&frame, 0xFFFFFFFFu);

    return read && !arch_frame_from_user(&frame) && frame.rax == 0xFFFFFFFFu;
}
