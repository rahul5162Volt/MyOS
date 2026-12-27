#include "ui_framebuffer_backend.h"

#include "font.h"
#include "framebuffer.h"
#include "renderer.h"
#include "video_info.h"

static unsigned int ui_framebuffer_columns;
static unsigned int ui_framebuffer_rows;

void ui_framebuffer_backend_init(void)
{
    video_info_t* video =
        (video_info_t*)VIDEO_INFO_ADDRESS;

    /* The kernel has already mapped the framebuffer; reuse that mapping. */
    renderer_init(
        framebuffer_get_address(),
        video->pitch,
        video->width,
        video->height,
        video->bpp
    );

    ui_framebuffer_columns =
        video->width / FONT_CELL_WIDTH;

    ui_framebuffer_rows =
        video->height / FONT_CELL_HEIGHT;
}

void ui_framebuffer_backend_draw_cell(
    unsigned int row,
    unsigned int column,
    char character,
    ui_color_t color
)
{
    unsigned int x;
    unsigned int y;

    if (column >= ui_framebuffer_columns ||
        row >= ui_framebuffer_rows)
    {
        return;
    }

    x = column * FONT_CELL_WIDTH;
    y = row * FONT_CELL_HEIGHT;

    renderer_fill_rect(
        x,
        y,
        FONT_CELL_WIDTH,
        FONT_CELL_HEIGHT,
        color.background
    );

    font_draw_char(
        x,
        y,
        character,
        color.foreground
    );
}
