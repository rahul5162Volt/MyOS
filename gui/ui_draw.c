#include "ui_draw.h"
#include "ui_backend.h"
#include "ui_framebuffer_backend.h"

void ui_draw_init(void)
{
    ui_backend_init();
}

void ui_draw_cell(
    unsigned int row,
    unsigned int column,
    char character,
    ui_color_t color
)
{
    ui_backend_draw_cell(
        row,
        column,
        character,
        color
    );
}

