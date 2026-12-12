#include "kernel_panic.h"

#include "kprintf.h"
#include "framebuffer.h"
#include "font.h"

#define PANIC_BACKGROUND 0x001F0000
#define PANIC_FOREGROUND 0x00FFFFFF

void kernel_panic(const char* reason)
{
    __asm__ volatile ("cli");

    if (reason == 0)
    {
        reason = "unknown reason";
    }

    kprintf("\n*** KERNEL PANIC: %s\n*** System halted.\n", reason);

    framebuffer_clear(PANIC_BACKGROUND);
    font_draw_string(40, 40, "KERNEL PANIC", PANIC_FOREGROUND);
    font_draw_string(40, 64, reason, PANIC_FOREGROUND);
    font_draw_string(40, 88, "System halted.", PANIC_FOREGROUND);

    while (1)
    {
        __asm__ volatile ("cli; hlt");
    }
}
