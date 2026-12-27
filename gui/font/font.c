#include "font.h"
#include "font_render.h"

void font_draw_char(
    uint16_t x,
    uint16_t y,
    char character,
    uint32_t color
)
{
    font_render_char(
        x,
        y,
        character,
        color
    );
}

