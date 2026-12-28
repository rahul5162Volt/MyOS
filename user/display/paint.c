#include "paint.h"

#include "font_layout.h"
#include "framebuffer.h"

/* The home screen's colors (screen_kit.h). */
#define COLOR_BACKGROUND 0x00141B26
#define COLOR_BAR        0x001D2736
#define COLOR_ACCENT     0x002F7DD1
#define COLOR_BORDER     0x003A475C
#define COLOR_TEXT       0x00FFFFFF
#define COLOR_MUTED      0x00B9C4D4
#define COLOR_OUTLINE    0x00000000

#define BAR_HEIGHT  32
#define TEXT_MARGIN 12
#define TEXT_TOP    6
#define LINE_HEIGHT 24

/* The canvas the font draws into. */
static canvas_t* paint_target;

/* The font renderer's way to a pixel: here it lands on the canvas. */
void framebuffer_blend_pixel(uint16_t x, uint16_t y, uint32_t color, uint8_t alpha)
{
    if (!rect_contains(paint_target->clip, x, y))
    {
        return;
    }

    uint32_t* pixel = &paint_target->pixels[y * paint_target->width + x];

    *pixel = framebuffer_mix(*pixel, color, alpha);
}

void framebuffer_put_pixel(uint16_t x, uint16_t y, uint32_t color)
{
    framebuffer_blend_pixel(x, y, color, 255);
}

static void paint_fill(canvas_t* canvas, rect_t rect, uint32_t color)
{
    rect = rect_intersect(rect, canvas->clip);

    for (int y = rect.y; y < rect.y + rect.height; ++y)
    {
        uint32_t* row = &canvas->pixels[y * canvas->width];

        for (int x = rect.x; x < rect.x + rect.width; ++x)
        {
            row[x] = color;
        }
    }
}

static void paint_text(int x, int y, const char* text, uint32_t color)
{
    /* A window partly off the left has negative x: it wraps and clips. */
    font_draw_string((uint16_t)x, (uint16_t)y, text, color);
}

static void paint_window(canvas_t* canvas, const window_t* window, int focused)
{
    rect_t frame = window->frame;

    if (rect_empty(rect_intersect(frame, canvas->clip)))
    {
        return;
    }

    paint_fill(canvas, frame, focused ? COLOR_ACCENT : COLOR_BORDER);
    paint_fill(canvas,
               (rect_t){frame.x + 1, frame.y + WINDOW_TITLE_HEIGHT, frame.width - 2,
                        frame.height - WINDOW_TITLE_HEIGHT - 1},
               COLOR_BAR);
    paint_text(frame.x + TEXT_MARGIN, frame.y + TEXT_TOP, window->title,
               focused ? COLOR_TEXT : COLOR_MUTED);

    for (int i = 0; i < WINDOW_LINES && window->lines[i] != 0; ++i)
    {
        paint_text(frame.x + TEXT_MARGIN,
                   frame.y + WINDOW_TITLE_HEIGHT + TEXT_MARGIN + i * LINE_HEIGHT, window->lines[i],
                   COLOR_TEXT);
    }
}

/* An arrow with its tip at (x, y): 'X' is the outline, '.' the inside. */
static void paint_pointer(canvas_t* canvas, int x, int y)
{
    /* clang-format off */
    static const char shape[PAINT_POINTER_HEIGHT][PAINT_POINTER_WIDTH + 1] = {
        "X           ",
        "XX          ",
        "X.X         ",
        "X..X        ",
        "X...X       ",
        "X....X      ",
        "X.....X     ",
        "X......X    ",
        "X.......X   ",
        "X........X  ",
        "X.........X ",
        "X......XXXXX",
        "X...X..X    ",
        "X..XX..X    ",
        "X.X  X..X   ",
        "XX   X..X   ",
        "X     X..X  ",
        "      X..X  ",
        "       XX   ",
    };
    /* clang-format on */

    for (int row = 0; row < PAINT_POINTER_HEIGHT; ++row)
    {
        for (int column = 0; column < PAINT_POINTER_WIDTH; ++column)
        {
            if (shape[row][column] != ' ')
            {
                paint_fill(canvas, (rect_t){x + column, y + row, 1, 1},
                           shape[row][column] == 'X' ? COLOR_OUTLINE : COLOR_TEXT);
            }
        }
    }
}

void paint_desktop(canvas_t* canvas, const desktop_t* desktop, int pointer_x, int pointer_y)
{
    paint_target = canvas;

    paint_fill(canvas, canvas->clip, COLOR_BACKGROUND);
    paint_fill(canvas, (rect_t){0, 0, canvas->width, BAR_HEIGHT}, COLOR_BAR);
    paint_fill(canvas, (rect_t){0, BAR_HEIGHT, canvas->width, 2}, COLOR_ACCENT);
    paint_text(16, 8, "MyOS desktop", COLOR_TEXT);
    paint_text(16, canvas->height - 32, "Drag a window by its title bar. Esc returns.", COLOR_TEXT);

    for (int i = 0; i < desktop->count; ++i)
    {
        paint_window(canvas, &desktop->windows[i], i == desktop->count - 1);
    }

    paint_pointer(canvas, pointer_x, pointer_y);
}
