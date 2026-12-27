#include "font_render.h"
#include "font_data.h"
#include "framebuffer.h"

/*
 * Glyphs are anti-aliased: 4 bits of coverage per pixel. Scales 1 and 2
 * have their own bitmaps; the splash logo has one for scale 6. Anything
 * else is the small bitmap stretched.
 */
static int font_index(char character)
{
    if (character < '!' || character > '~')
        return -1;

    return character - '!';
}

int font_has_glyph(char character)
{
    return font_index(character) >= 0;
}

static void font_draw_bitmap(
    uint16_t x,
    uint16_t y,
    const uint8_t* bitmap,
    uint16_t width,
    uint16_t height,
    uint32_t color,
    uint8_t scale
)
{
    for (uint32_t row = 0; row < height; row++)
    {
        for (uint32_t column = 0; column < width; column++)
        {
            uint8_t pair = bitmap[(row * width + column) / 2];
            uint8_t level = (column & 1) ? (pair & 0x0F) : (pair >> 4);

            if (level == 0)
                continue;

            for (uint32_t sy = 0; sy < scale; sy++)
            {
                for (uint32_t sx = 0; sx < scale; sx++)
                {
                    framebuffer_blend_pixel(
                        (uint16_t)(x + column * scale + sx),
                        (uint16_t)(y + row * scale + sy),
                        color,
                        (uint8_t)(level * 17)
                    );
                }
            }
        }
    }
}

void font_render_char(
    uint16_t x,
    uint16_t y,
    char character,
    uint32_t color
)
{
    font_render_char_scaled(x, y, character, color, 1);
}

void font_render_char_scaled(
    uint16_t x,
    uint16_t y,
    char character,
    uint32_t color,
    uint8_t scale
)
{
    int index = font_index(character);

    if (index < 0 || scale == 0)
        return;

    if (scale == 2)
    {
        font_draw_bitmap(x, y, font_medium[index],
                         FONT_MEDIUM_WIDTH, FONT_MEDIUM_HEIGHT, color, 1);
        return;
    }

    if (scale == 6)
    {
        for (uint32_t i = 0; font_logo_characters[i] != '\0'; ++i)
        {
            if (font_logo_characters[i] == character)
            {
                font_draw_bitmap(x, y, font_logo[i],
                                 FONT_LOGO_WIDTH, FONT_LOGO_HEIGHT, color, 1);
                return;
            }
        }
    }

    font_draw_bitmap(x, y, font_small[index],
                     FONT_SMALL_WIDTH, FONT_SMALL_HEIGHT, color, scale);
}
