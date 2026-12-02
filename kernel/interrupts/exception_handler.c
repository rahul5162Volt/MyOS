#include "exception_handler.h"

#include "exception.h"
#include "framebuffer.h"
#include "font.h"
#include "kernel_panic.h"

#include "exception_format.h"

void exception_handler(exception_frame_t* frame)
{
    if (frame == 0)
    {
        kernel_panic();
    }

    char vector_text[11];
    char error_text[11];

    char eip_text[11];
    char cs_text[11];
    char eflags_text[11];

    framebuffer_clear(0x001F0000);

    exception_format_uint32_hex(
        frame->vector,
        vector_text
    );

    exception_format_uint32_hex(
        frame->error_code,
        error_text
    );

    exception_format_uint32_hex(
        frame->eip,
        eip_text
    );

    exception_format_uint32_hex(
        frame->cs,
        cs_text
    );

    exception_format_uint32_hex(
        frame->eflags,
        eflags_text
    );

    font_draw_string(
        40,
        40,
        exception_name((unsigned char)frame->vector),
        0x00FFFFFF
    );

    font_draw_string(
        40,
        64,
        "Vector:",
        0x00FFFFFF
    );

    font_draw_string(
        120,
        64,
        vector_text,
        0x00FFFFFF
    );

    font_draw_string(
        40,
        88,
        "Error:",
        0x00FFFFFF
    );

    font_draw_string(
        120,
        88,
        error_text,
        0x00FFFFFF
    );

    font_draw_string(
        40,
        112,
        "EIP:",
        0x00FFFFFF
    );

    font_draw_string(
        120,
        112,
        eip_text,
        0x00FFFFFF
    );

    font_draw_string(
        40,
        136,
        "CS:",
        0x00FFFFFF
    );

    font_draw_string(
        120,
        136,
        cs_text,
        0x00FFFFFF
    );

    font_draw_string(
        40,
        160,
        "EFLAGS:",
        0x00FFFFFF
    );

    font_draw_string(
        120,
        160,
        eflags_text,
        0x00FFFFFF
    );

    kernel_panic();
}
