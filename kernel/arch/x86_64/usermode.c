#include "arch.h"
#include "kernel_panic.h"

/*
 * Programs come to the 64-bit kernel with #100. Until then
 * program_start() refuses, so nothing gets here.
 */
void cpu_enter_user_mode(uintptr_t entry, uintptr_t stack_top)
{
    (void)entry;
    (void)stack_top;
    kernel_panic("the 64-bit kernel can't run programs yet");
}
