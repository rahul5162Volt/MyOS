#include "selftest.h"

#include <stdint.h>

#include "paint.h"
#include "syscall/syscall_numbers.h"
#include "window.h"

#define SIDE 200

static uint32_t selftest_pixels[SIDE * SIDE];

static int selftest_at(const desktop_t* desktop, int index, int x, int y)
{
    rect_t frame = desktop->windows[index].frame;

    return frame.x == x && frame.y == y;
}

/* Two overlapping windows, "a" behind "b". */
static void selftest_desktop(desktop_t* desktop)
{
    desktop_init(desktop, (rect_t){0, 20, SIDE, SIDE - 20});
    desktop_add(desktop, (window_t){{10, 40, 100, 80}, "a", {0}});
    desktop_add(desktop, (window_t){{60, 80, 100, 80}, "b", {0}});
}

static int selftest_focus(void)
{
    desktop_t desktop;

    selftest_desktop(&desktop);

    if (desktop_window_at(&desktop, 70, 90) != 1 || desktop_window_at(&desktop, 20, 50) != 0 ||
        desktop_window_at(&desktop, 5, 5) != -1)
    {
        return 0;
    }

    /* Moving over a window without pressing changes nothing. */
    if (!rect_empty(desktop_mouse(&desktop, 20, 90, 0)))
    {
        return 0;
    }

    /* A click inside "a", below its title, raises it and drags nothing. */
    rect_t damage = desktop_mouse(&desktop, 20, 90, SYSCALL_MOUSE_LEFT);

    return !rect_empty(damage) && !desktop.dragging && desktop.windows[1].title[0] == 'a' &&
           rect_empty(desktop_mouse(&desktop, 30, 100, SYSCALL_MOUSE_LEFT)) &&
           selftest_at(&desktop, 1, 10, 40);
}

static int selftest_drag(void)
{
    desktop_t desktop;

    selftest_desktop(&desktop);

    /* Press on the title of "a", 10 pixels in from its corner. */
    desktop_mouse(&desktop, 20, 50, SYSCALL_MOUSE_LEFT);

    rect_t damage = desktop_mouse(&desktop, 50, 70, SYSCALL_MOUSE_LEFT);

    if (!selftest_at(&desktop, 1, 40, 60) || damage.x != 10 || damage.y != 40 ||
        damage.width != 130 || damage.height != 100)
    {
        return 0;
    }

    /* The title bar can't leave the area. */
    desktop_mouse(&desktop, -500, -500, SYSCALL_MOUSE_LEFT);

    if (!selftest_at(&desktop, 1, WINDOW_GRIP - 100, 20))
    {
        return 0;
    }

    desktop_mouse(&desktop, 900, 900, SYSCALL_MOUSE_LEFT);

    if (!selftest_at(&desktop, 1, SIDE - WINDOW_GRIP, SIDE - WINDOW_TITLE_HEIGHT))
    {
        return 0;
    }

    /* Released: the window stays. */
    desktop_mouse(&desktop, 900, 900, 0);

    return !desktop.dragging && rect_empty(desktop_mouse(&desktop, 20, 20, 0));
}

static int selftest_paint(void)
{
    desktop_t desktop;
    canvas_t canvas = {selftest_pixels, SIDE, SIDE, {0, 0, SIDE, SIDE}};

    selftest_desktop(&desktop);
    /* Partly off the left: nothing may land outside the picture. */
    desktop.windows[1].frame.x = -40;
    paint_desktop(&canvas, &desktop, SIDE - 3, SIDE - 3);

    uint32_t corner = selftest_pixels[40 * SIDE + 10];
    uint32_t tip = selftest_pixels[(SIDE - 3) * SIDE + SIDE - 3];

    if (corner == selftest_pixels[50 * SIDE + 150] || tip != 0)
    {
        return 0;
    }

    /* Only the clip changes. */
    selftest_pixels[0] = 0x123456;
    canvas.clip = (rect_t){1, 1, 4, 4};
    paint_desktop(&canvas, &desktop, 0, 0);

    return selftest_pixels[0] == 0x123456;
}

int selftest_windows(void)
{
    if (!selftest_focus())
    {
        return 1;
    }

    if (!selftest_drag())
    {
        return 2;
    }

    return selftest_paint() ? 0 : 3;
}
