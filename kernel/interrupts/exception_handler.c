#include "exception_handler.h"

#include <stdint.h>

#include "exception.h"
#include "exception_format.h"
#include "exception_vectors.h"
#include "framebuffer.h"
#include "font.h"
#include "kprintf.h"
#include "process/process.h"

#define EXCEPTION_BACKGROUND 0x001F0000
#define EXCEPTION_FOREGROUND 0x00FFFFFF
#define EXCEPTION_ACCENT     0x00FFD080

#define EXCEPTION_LEFT_X   40
#define EXCEPTION_RIGHT_X  340
#define EXCEPTION_TOP_Y    40
#define EXCEPTION_LINE     24

static uint32_t exception_read_cr2(void)
{
    uint32_t value;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(value));
    return value;
}

static void exception_draw_value(
    uint16_t x,
    uint16_t y,
    const char* label,
    uint32_t value
)
{
    char text[11];

    exception_format_uint32_hex(value, text);

    font_draw_string(x, y, label, EXCEPTION_FOREGROUND);
    font_draw_string(x + 80, y, text, EXCEPTION_FOREGROUND);
}

static void exception_log(
    const exception_frame_t* frame,
    const char* name,
    uint32_t cr2
)
{
    kprintf("\n*** CPU EXCEPTION %u: %s\n", (unsigned)frame->vector, name);
    kprintf("    error=%08x  eip=%08x  cs=%04x  eflags=%08x\n",
        (unsigned)frame->error_code, (unsigned)frame->eip, (unsigned)frame->cs, (unsigned)frame->eflags);
    kprintf("    eax=%08x ebx=%08x ecx=%08x edx=%08x\n",
        (unsigned)frame->eax, (unsigned)frame->ebx, (unsigned)frame->ecx, (unsigned)frame->edx);
    kprintf("    esi=%08x edi=%08x ebp=%08x esp=%08x\n",
        (unsigned)frame->esi, (unsigned)frame->edi, (unsigned)frame->ebp, (unsigned)frame->esp);

    if (frame->vector == EXCEPTION_PAGE_FAULT)
    {
        kprintf("    cr2=%08x (%s, %s, %s)\n",
            (unsigned)cr2,
            (frame->error_code & 0x1) ? "protection violation"
                                      : "page not present",
            (frame->error_code & 0x2) ? "write" : "read",
            (frame->error_code & 0x4) ? "user mode" : "kernel mode");
    }

    kprintf("*** System halted.\n");
}

/*
 * A fault in ring 3 is the program's own problem: its process ends and
 * the kernel carries on. NMI, double fault and machine check are about
 * the machine, not the program.
 */
static int exception_is_user_fault(const exception_frame_t* frame)
{
    return (frame->cs & 3) == 3 &&
           frame->vector != EXCEPTION_NMI &&
           frame->vector != EXCEPTION_DOUBLE_FAULT &&
           frame->vector != EXCEPTION_MACHINE_CHECK &&
           process_current() != 0;
}

void exception_handler(exception_frame_t* frame)
{
    if (frame == 0)
    {
        kprintf("\n*** exception_handler: null frame\n");

        while (1)
        {
            __asm__ volatile ("cli; hlt");
        }
    }

    /* Read CR2 first: a later fault would overwrite it. */
    uint32_t cr2 = exception_read_cr2();

    const char* name =
        exception_name((unsigned char)frame->vector);

    if (exception_is_user_fault(frame))
    {
        kprintf("user fault: pid %u: %s, eip=%08x cr2=%08x: process ended\n",
            (unsigned)process_current()->pid, name, (unsigned)frame->eip,
            frame->vector == EXCEPTION_PAGE_FAULT ? (unsigned)cr2 : 0u);

        process_exit(PROCESS_EXIT_FAULT(frame->vector));
    }

    exception_log(frame, name, cr2);

    framebuffer_clear(EXCEPTION_BACKGROUND);

    uint16_t y = EXCEPTION_TOP_Y;

    font_draw_string(EXCEPTION_LEFT_X, y, name, EXCEPTION_ACCENT);
    y += EXCEPTION_LINE * 2;

    exception_draw_value(EXCEPTION_LEFT_X,  y, "Vector:", frame->vector);
    exception_draw_value(EXCEPTION_RIGHT_X, y, "Error:",  frame->error_code);
    y += EXCEPTION_LINE;

    exception_draw_value(EXCEPTION_LEFT_X,  y, "EIP:",    frame->eip);
    exception_draw_value(EXCEPTION_RIGHT_X, y, "CR2:",    cr2);
    y += EXCEPTION_LINE;

    exception_draw_value(EXCEPTION_LEFT_X,  y, "CS:",     frame->cs);
    exception_draw_value(EXCEPTION_RIGHT_X, y, "EFLAGS:", frame->eflags);
    y += EXCEPTION_LINE * 2;

    exception_draw_value(EXCEPTION_LEFT_X,  y, "EAX:", frame->eax);
    exception_draw_value(EXCEPTION_RIGHT_X, y, "EBX:", frame->ebx);
    y += EXCEPTION_LINE;

    exception_draw_value(EXCEPTION_LEFT_X,  y, "ECX:", frame->ecx);
    exception_draw_value(EXCEPTION_RIGHT_X, y, "EDX:", frame->edx);
    y += EXCEPTION_LINE;

    exception_draw_value(EXCEPTION_LEFT_X,  y, "ESI:", frame->esi);
    exception_draw_value(EXCEPTION_RIGHT_X, y, "EDI:", frame->edi);
    y += EXCEPTION_LINE;

    exception_draw_value(EXCEPTION_LEFT_X,  y, "EBP:", frame->ebp);
    exception_draw_value(EXCEPTION_RIGHT_X, y, "ESP:", frame->esp);
    y += EXCEPTION_LINE * 2;

    font_draw_string(EXCEPTION_LEFT_X, y,
        "System halted. Full details on serial port COM1.",
        EXCEPTION_FOREGROUND);

    while (1)
    {
        __asm__ volatile ("cli; hlt");
    }
}
