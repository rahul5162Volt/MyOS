/* The register report of a kernel fault. */
#include <stdint.h>

#include "arch.h"
#include "interrupts/exception_vectors.h"
#include "font.h"
#include "framebuffer.h"
#include "kprintf.h"

#define EXCEPTION_BACKGROUND 0x001F0000
#define EXCEPTION_FOREGROUND 0x00FFFFFF
#define EXCEPTION_ACCENT     0x00FFD080

#define EXCEPTION_LEFT_X  40
#define EXCEPTION_RIGHT_X 420
#define EXCEPTION_TOP_Y   40
#define EXCEPTION_LINE    24

static void exception_draw_value(uint16_t x, uint16_t y, const char* label, uint64_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[17];

    for (unsigned i = 0; i < 16; ++i)
    {
        text[i] = digits[(value >> (60 - 4 * i)) & 0xF];
    }

    text[16] = '\0';

    font_draw_string(x, y, label, EXCEPTION_FOREGROUND);
    font_draw_string(x + 80, y, text, EXCEPTION_FOREGROUND);
}

void arch_exception_log(const exception_frame_t* frame, const char* name, uintptr_t cr2)
{
    kprintf("\n*** CPU EXCEPTION %u: %s\n", (unsigned)frame->vector, name);
    kprintf("    error=%08x  rip=%p  cs=%04x  rflags=%08x\n", (unsigned)frame->error_code,
            (void*)frame->rip, (unsigned)frame->cs, (unsigned)frame->rflags);
    kprintf("    rax=%p rbx=%p rcx=%p rdx=%p\n", (void*)frame->rax, (void*)frame->rbx,
            (void*)frame->rcx, (void*)frame->rdx);
    kprintf("    rsi=%p rdi=%p rbp=%p rsp=%p\n", (void*)frame->rsi, (void*)frame->rdi,
            (void*)frame->rbp, (void*)frame->rsp);
    kprintf("    r8 =%p r9 =%p r10=%p r11=%p\n", (void*)frame->r8, (void*)frame->r9,
            (void*)frame->r10, (void*)frame->r11);
    kprintf("    r12=%p r13=%p r14=%p r15=%p\n", (void*)frame->r12, (void*)frame->r13,
            (void*)frame->r14, (void*)frame->r15);

    if (frame->vector == EXCEPTION_PAGE_FAULT)
    {
        kprintf("    cr2=%p (%s, %s, %s)\n", (void*)cr2,
                (frame->error_code & 0x1) ? "protection violation" : "page not present",
                (frame->error_code & 0x2) ? "write" : "read",
                (frame->error_code & 0x4) ? "user mode" : "kernel mode");
    }

    kprintf("*** System halted.\n");
}

void arch_exception_draw(const exception_frame_t* frame, const char* name, uintptr_t cr2)
{
    const struct
    {
        const char* label;
        uint64_t value;
    } values[] = {
        {"Vector:", frame->vector}, {"Error:", frame->error_code},
        {"RIP:", frame->rip},       {"CR2:", cr2},
        {"CS:", frame->cs},         {"RFLAGS:", frame->rflags},
        {"RAX:", frame->rax},       {"RBX:", frame->rbx},
        {"RCX:", frame->rcx},       {"RDX:", frame->rdx},
        {"RSI:", frame->rsi},       {"RDI:", frame->rdi},
        {"RBP:", frame->rbp},       {"RSP:", frame->rsp},
        {"R8:", frame->r8},         {"R9:", frame->r9},
        {"R10:", frame->r10},       {"R11:", frame->r11},
        {"R12:", frame->r12},       {"R13:", frame->r13},
        {"R14:", frame->r14},       {"R15:", frame->r15},
    };

    framebuffer_clear(EXCEPTION_BACKGROUND);

    uint16_t y = EXCEPTION_TOP_Y;

    font_draw_string(EXCEPTION_LEFT_X, y, name, EXCEPTION_ACCENT);
    y += EXCEPTION_LINE * 2;

    for (unsigned i = 0; i < sizeof(values) / sizeof(values[0]); i += 2)
    {
        exception_draw_value(EXCEPTION_LEFT_X, y, values[i].label, values[i].value);
        exception_draw_value(EXCEPTION_RIGHT_X, y, values[i + 1].label, values[i + 1].value);
        y += EXCEPTION_LINE;
    }

    y += EXCEPTION_LINE;
    font_draw_string(EXCEPTION_LEFT_X, y, "System halted. Full details on serial port COM1.",
                     EXCEPTION_FOREGROUND);
}
