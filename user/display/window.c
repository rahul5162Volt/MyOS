#include "window.h"

#include "syscall/syscall_numbers.h"

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

static int max_int(int a, int b)
{
    return a > b ? a : b;
}

int rect_empty(rect_t rect)
{
    return rect.width <= 0 || rect.height <= 0;
}

int rect_contains(rect_t rect, int x, int y)
{
    return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

rect_t rect_union(rect_t a, rect_t b)
{
    if (rect_empty(a))
    {
        return b;
    }

    if (rect_empty(b))
    {
        return a;
    }

    int x = min_int(a.x, b.x);
    int y = min_int(a.y, b.y);

    return (rect_t){x, y, max_int(a.x + a.width, b.x + b.width) - x,
                    max_int(a.y + a.height, b.y + b.height) - y};
}

rect_t rect_intersect(rect_t a, rect_t b)
{
    int x = max_int(a.x, b.x);
    int y = max_int(a.y, b.y);

    return (rect_t){x, y, min_int(a.x + a.width, b.x + b.width) - x,
                    min_int(a.y + a.height, b.y + b.height) - y};
}

void desktop_init(desktop_t* desktop, rect_t area)
{
    *desktop = (desktop_t){.area = area};
}

int desktop_add(desktop_t* desktop, window_t window)
{
    if (desktop->count == WINDOW_MAX)
    {
        return 0;
    }

    desktop->windows[desktop->count++] = window;
    desktop->dragging = 0;

    return 1;
}

int desktop_window_at(const desktop_t* desktop, int x, int y)
{
    for (int i = desktop->count - 1; i >= 0; --i)
    {
        if (rect_contains(desktop->windows[i].frame, x, y))
        {
            return i;
        }
    }

    return -1;
}

static void desktop_raise(desktop_t* desktop, int index)
{
    window_t window = desktop->windows[index];

    for (int i = index; i < desktop->count - 1; ++i)
    {
        desktop->windows[i] = desktop->windows[i + 1];
    }

    desktop->windows[desktop->count - 1] = window;
}

rect_t desktop_remove(desktop_t* desktop, int app)
{
    for (int i = 0; i < desktop->count; ++i)
    {
        if (desktop->windows[i].app != app)
        {
            continue;
        }

        rect_t frame = desktop->windows[i].frame;

        desktop_raise(desktop, i);
        --desktop->count;
        desktop->dragging = 0;

        /* The one now in front takes the focus color. */
        return desktop->count != 0 ? rect_union(frame, desktop->windows[desktop->count - 1].frame)
                                   : frame;
    }

    return (rect_t){0, 0, 0, 0};
}

int desktop_focused_app(const desktop_t* desktop)
{
    return desktop->count != 0 ? desktop->windows[desktop->count - 1].app : 0;
}

static rect_t desktop_press(desktop_t* desktop, int x, int y)
{
    rect_t damage = {0, 0, 0, 0};
    int index = desktop_window_at(desktop, x, y);

    if (index < 0)
    {
        return damage;
    }

    if (index != desktop->count - 1)
    {
        /* The old front window loses the focus color. */
        damage =
            rect_union(desktop->windows[desktop->count - 1].frame, desktop->windows[index].frame);
        desktop_raise(desktop, index);
    }

    rect_t frame = desktop->windows[desktop->count - 1].frame;

    if (y < frame.y + WINDOW_TITLE_HEIGHT && desktop->windows[desktop->count - 1].app != 0 &&
        x >= frame.x + frame.width - WINDOW_CLOSE_WIDTH)
    {
        desktop->close_app = desktop->windows[desktop->count - 1].app;
    }
    else if (y < frame.y + WINDOW_TITLE_HEIGHT)
    {
        desktop->dragging = 1;
        desktop->grab_x = x - frame.x;
        desktop->grab_y = y - frame.y;
    }

    return damage;
}

/* Moves the dragged window, keeping enough of its title bar to grab. */
static rect_t desktop_drag(desktop_t* desktop, int x, int y)
{
    rect_t* frame = &desktop->windows[desktop->count - 1].frame;
    rect_t before = *frame;
    rect_t area = desktop->area;

    frame->x = max_int(area.x + WINDOW_GRIP - frame->width,
                       min_int(x - desktop->grab_x, area.x + area.width - WINDOW_GRIP));
    frame->y =
        max_int(area.y, min_int(y - desktop->grab_y, area.y + area.height - WINDOW_TITLE_HEIGHT));

    if (frame->x == before.x && frame->y == before.y)
    {
        return (rect_t){0, 0, 0, 0};
    }

    return rect_union(before, *frame);
}

rect_t desktop_mouse(desktop_t* desktop, int x, int y, uint32_t buttons)
{
    rect_t damage = {0, 0, 0, 0};
    int held = (buttons & SYSCALL_MOUSE_LEFT) != 0;
    int was_held = (desktop->buttons & SYSCALL_MOUSE_LEFT) != 0;

    desktop->buttons = buttons;
    desktop->close_app = 0;

    if (held && !was_held)
    {
        damage = desktop_press(desktop, x, y);
    }

    /* A release still moves the window to where the button came up. */
    if (desktop->dragging)
    {
        damage = rect_union(damage, desktop_drag(desktop, x, y));
        desktop->dragging = held;
    }

    return damage;
}
