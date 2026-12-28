#include "selftest.h"

#include <stdint.h>

#include "apps.h"
#include "lib/string.h"
#include "paint.h"
#include "stdlib.h"
#include "syscall.h"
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
    desktop_add(desktop, (window_t){{10, 40, 100, 80}, "a", {0}, 0});
    desktop_add(desktop, (window_t){{60, 80, 100, 80}, "b", {0}, 0});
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
    paint_desktop(&canvas, &desktop, 0, SIDE - 3, SIDE - 3);

    uint32_t corner = selftest_pixels[40 * SIDE + 10];
    uint32_t tip = selftest_pixels[(SIDE - 3) * SIDE + SIDE - 3];

    if (corner == selftest_pixels[50 * SIDE + 150] || tip != 0)
    {
        return 0;
    }

    /* Only the clip changes. */
    selftest_pixels[0] = 0x123456;
    canvas.clip = (rect_t){1, 1, 4, 4};
    paint_desktop(&canvas, &desktop, 0, 0, 0);

    return selftest_pixels[0] == 0x123456;
}

/* The close box of a program's window, and taking the window away. */
static int selftest_close(void)
{
    desktop_t desktop;

    selftest_desktop(&desktop);
    desktop.windows[0].app = 1;

    /* The title bar of "a", at its right end. */
    desktop_mouse(&desktop, 100, 50, SYSCALL_MOUSE_LEFT);

    if (desktop.close_app != 1 || desktop.dragging || desktop_focused_app(&desktop) != 1)
    {
        return 0;
    }

    return !rect_empty(desktop_remove(&desktop, 1)) && desktop.count == 1 &&
           desktop_focused_app(&desktop) == 0 && desktop.windows[0].title[0] == 'b' &&
           rect_empty(desktop_remove(&desktop, 1));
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

    if (!selftest_paint())
    {
        return 3;
    }

    return selftest_close() ? 0 : 4;
}

/* Reads a program's output until it ends. Returns 0 if it takes too long. */
static int selftest_finish(app_t* app, uint32_t* drawn)
{
    window_event_t event;

    for (uint32_t waited = 0; waited < 500; ++waited)
    {
        int result;

        while ((result = sys_window_read(app->id, &event)) == 1)
        {
            apps_apply(app, &event);
            *drawn += event.kind == WINDOW_EVENT_RECT || event.kind == WINDOW_EVENT_TEXT;
        }

        if (result == SYSCALL_WINDOW_ENDED)
        {
            return 1;
        }

        sys_sleep(10);
    }

    return 0;
}

static int selftest_start(app_t* app, const char* path, char* const* argv)
{
    apps_clear(app);
    app->id = sys_window_start(path, argv, SCREEN_POINT(APPS_WIDTH, APPS_HEIGHT));

    return app->id > 0;
}

/* Types into the window, a key at a time: "\n" is Enter. */
static void selftest_type(int id, const char* text)
{
    for (; *text != '\0'; ++text)
    {
        uint32_t code = *text == '\n' ? 0x1C : 0x02;

        sys_window_key(id, code | ((uint32_t)(uint8_t)*text << 16));
    }
}

static uint32_t selftest_processes(void)
{
    process_info_t info;
    uint32_t count = 0;

    while (sys_process_info(count, &info) == 1)
    {
        ++count;
    }

    return count;
}

int selftest_apps(void)
{
    static app_t app;
    char* echo[] = {"sh", "-c", "echo", "in a window", 0};
    char* shell[] = {"sh", 0};
    char* editor[] = {"edit", "/no-such.txt", 0};
    uint32_t drawn = 0;
    uint32_t processes = selftest_processes();

    app.pixels = malloc(APPS_WIDTH * APPS_HEIGHT * sizeof(*app.pixels));

    if (app.pixels == 0)
    {
        return 9;
    }

    if (!selftest_start(&app, "/bin/sh.elf", echo) || !selftest_finish(&app, &drawn) ||
        strcmp(app.cells[0], "in a window") != 0)
    {
        return 1;
    }

    /* The keys are the window's own, and a program it starts is in it too. */
    if (!selftest_start(&app, "/bin/sh.elf", shell))
    {
        return 2;
    }

    selftest_type(app.id, "sh -c echo two\nexit\n");

    if (!selftest_finish(&app, &drawn) || strcmp(app.cells[2], "two") != 0)
    {
        return 3;
    }

    /* The editor draws; Esc ends it. */
    if (!selftest_start(&app, "/bin/edit.elf", editor))
    {
        return 4;
    }

    sys_window_key(app.id, 0x01);

    if (!selftest_finish(&app, &drawn) || drawn == 0 || !app.drawing)
    {
        return 5;
    }

    /* Closing ends a program that waits for keys. */
    if (!selftest_start(&app, "/bin/sh.elf", shell))
    {
        return 6;
    }

    sys_sleep(50);

    if (!sys_window_close(app.id) || !selftest_finish(&app, &drawn))
    {
        return 7;
    }

    return selftest_processes() == processes ? 0 : 8;
}
