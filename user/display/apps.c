#include "apps.h"

#include "lib/string.h"

/* The colors of the kernel's Shell screen. */
#define APPS_BACKGROUND 0x00141B26
#define APPS_TEXT       0x00FFFFFF
#define APPS_CURSOR     0x002F7DD1

#define APPS_MARGIN      8
#define APPS_ADVANCE     10 /* how far the font moves per character */
#define APPS_LINE_HEIGHT 16

void apps_clear(app_t* app)
{
    memset(app->cells, 0, sizeof(app->cells));
    app->row = 0;
    app->column = 0;
    app->drawing = 0;
}

static void apps_new_line(app_t* app)
{
    app->column = 0;

    if (app->row < APPS_ROWS - 1)
    {
        ++app->row;
        return;
    }

    memmove(app->cells[0], app->cells[1], sizeof(app->cells) - sizeof(app->cells[0]));
    memset(app->cells[app->row], 0, sizeof(app->cells[0]));
}

static void apps_print(app_t* app, const char* text, uint32_t length)
{
    app->drawing = 0;

    for (uint32_t i = 0; i < length; ++i)
    {
        char character = text[i];

        if (character == '\b')
        {
            if (app->column != 0)
            {
                app->cells[app->row][--app->column] = '\0';
            }
        }
        else if (character == '\n')
        {
            apps_new_line(app);
        }
        else
        {
            if (app->column == APPS_COLUMNS)
            {
                apps_new_line(app);
            }

            app->cells[app->row][app->column++] =
                (character >= ' ' && character <= '~') ? character : '?';
        }
    }
}

/* The picture as something to draw on, empty if text was showing. */
static canvas_t apps_picture(app_t* app)
{
    canvas_t picture = {app->pixels, APPS_WIDTH, APPS_HEIGHT, {0, 0, APPS_WIDTH, APPS_HEIGHT}};

    if (!app->drawing)
    {
        app->drawing = 1;
        paint_fill(&picture, picture.clip, APPS_BACKGROUND);
    }

    return picture;
}

void apps_apply(app_t* app, const window_event_t* event)
{
    int x = (int)(event->position & 0xFFFF);
    int y = (int)(event->position >> 16);

    if (event->kind == WINDOW_EVENT_PRINT && event->length <= sizeof(event->text))
    {
        apps_print(app, event->text, event->length);
    }
    else if (event->kind == WINDOW_EVENT_CLEAR)
    {
        apps_clear(app);
    }
    else if (event->kind == WINDOW_EVENT_RECT && app->pixels != 0)
    {
        canvas_t picture = apps_picture(app);

        paint_fill(&picture, (rect_t){x, y, (int)(event->size & 0xFFFF), (int)(event->size >> 16)},
                   event->color);
    }
    else if (event->kind == WINDOW_EVENT_TEXT && app->pixels != 0)
    {
        canvas_t picture = apps_picture(app);

        /* The program ended its text with a 0; make sure of it. */
        char text[SYSCALL_DRAW_TEXT_MAX];

        memcpy(text, event->text, sizeof(text));
        text[sizeof(text) - 1] = '\0';
        paint_string(&picture, x, y, text, event->color & 0x00FFFFFF,
                     event->color >> 24 == 2 ? 2 : 1);
    }
}

void apps_paint(canvas_t* canvas, const app_t* app, int x, int y)
{
    rect_t inside = rect_intersect((rect_t){x, y, APPS_WIDTH, APPS_HEIGHT}, canvas->clip);

    if (rect_empty(inside))
    {
        return;
    }

    if (app->drawing)
    {
        for (int row = inside.y; row < inside.y + inside.height; ++row)
        {
            memcpy(&canvas->pixels[row * canvas->width + inside.x],
                   &app->pixels[(row - y) * APPS_WIDTH + inside.x - x],
                   (uint32_t)inside.width * sizeof(*canvas->pixels));
        }

        return;
    }

    paint_fill(canvas, inside, APPS_BACKGROUND);

    for (int row = 0; row < APPS_ROWS; ++row)
    {
        paint_string(canvas, x + APPS_MARGIN, y + APPS_MARGIN + row * APPS_LINE_HEIGHT,
                     app->cells[row], APPS_TEXT, 1);
    }

    paint_fill(canvas,
               (rect_t){x + APPS_MARGIN + app->column * APPS_ADVANCE,
                        y + APPS_MARGIN + (app->row + 1) * APPS_LINE_HEIGHT - 3, 8, 2},
               APPS_CURSOR);
}
