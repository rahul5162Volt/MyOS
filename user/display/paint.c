#include "paint.h"

#include "apps.h"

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

void paint_fill(canvas_t* canvas, rect_t rect, uint32_t color)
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

void paint_string(canvas_t* canvas, int x, int y, const char* text, uint32_t color, int scale)
{
    paint_target = canvas;

    /* A window partly off the left has negative x: it wraps and clips. */
    font_draw_string_scaled((uint16_t)x, (uint16_t)y, text, color, (uint8_t)scale);
}

static const struct
{
    const char* label;
    int from_right;
    int width;
} paint_buttons[] = {{"Shell", 264, 80}, {"Editor", 176, 80}, {"Exit", 88, 80}};

static rect_t paint_button(int width, int button)
{
    return (rect_t){width - paint_buttons[button].from_right, 3, paint_buttons[button].width, 26};
}

int paint_button_at(int width, int x, int y)
{
    for (int i = 0; i < 3; ++i)
    {
        if (rect_contains(paint_button(width, i), x, y))
        {
            return i + 1;
        }
    }

    return 0;
}

static void paint_window(canvas_t* canvas, const window_t* window, const struct app* apps,
                         int focused)
{
    rect_t frame = window->frame;

    if (rect_empty(rect_intersect(frame, canvas->clip)))
    {
        return;
    }

    paint_fill(canvas, frame, focused ? COLOR_ACCENT : COLOR_BORDER);
    paint_string(canvas, frame.x + TEXT_MARGIN, frame.y + TEXT_TOP, window->title,
                 focused ? COLOR_TEXT : COLOR_MUTED, 1);

    if (window->app != 0 && apps != 0)
    {
        paint_string(canvas, frame.x + frame.width - 19, frame.y + TEXT_TOP, "X", COLOR_TEXT, 1);
        apps_paint(canvas, &apps[window->app - 1], frame.x + 1, frame.y + WINDOW_TITLE_HEIGHT);
        return;
    }

    paint_fill(canvas,
               (rect_t){frame.x + 1, frame.y + WINDOW_TITLE_HEIGHT, frame.width - 2,
                        frame.height - WINDOW_TITLE_HEIGHT - 1},
               COLOR_BAR);

    for (int i = 0; i < WINDOW_LINES && window->lines[i] != 0; ++i)
    {
        paint_string(canvas, frame.x + TEXT_MARGIN,
                     frame.y + WINDOW_TITLE_HEIGHT + TEXT_MARGIN + i * LINE_HEIGHT,
                     window->lines[i], COLOR_TEXT, 1);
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

void paint_desktop(canvas_t* canvas, const desktop_t* desktop, const struct app* apps,
                   int pointer_x, int pointer_y)
{
    paint_target = canvas;

    paint_fill(canvas, canvas->clip, COLOR_BACKGROUND);
    paint_fill(canvas, (rect_t){0, 0, canvas->width, BAR_HEIGHT}, COLOR_BAR);
    paint_fill(canvas, (rect_t){0, BAR_HEIGHT, canvas->width, 2}, COLOR_ACCENT);
    paint_string(canvas, 16, 8, "MyOS desktop", COLOR_TEXT, 1);

    for (int i = 0; i < 3; ++i)
    {
        rect_t button = paint_button(canvas->width, i);

        paint_fill(canvas, button, COLOR_BORDER);
        paint_string(canvas, button.x + 12, button.y + 5, paint_buttons[i].label, COLOR_TEXT, 1);
    }

    paint_string(canvas, 16, canvas->height - 32,
                 "Drag a window by its title bar. Ctrl+Q leaves the desktop.", COLOR_TEXT, 1);

    for (int i = 0; i < desktop->count; ++i)
    {
        paint_window(canvas, &desktop->windows[i], apps, i == desktop->count - 1);
    }

    paint_pointer(canvas, pointer_x, pointer_y);
}
