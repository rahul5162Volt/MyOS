/*
 * The display server: it takes the screen and runs the window manager.
 * Windows move by their title bars. The shell and the editor run in
 * windows of their own; keys go to the front one. Ctrl+Q (or the Exit
 * button, or Esc with no program in front) gives the screen back.
 *
 * The kernel diagnostics run it as `display --selftest` and
 * `display --windows` and `--apps`, which change nothing on the screen, and as
 * `display --badwrite` and `display --badmouse`, which must fault.
 */

#include <stdint.h>

#include "apps.h"
#include "lib/string.h"
#include "paint.h"
#include "selftest.h"
#include "stdio.h"
#include "stdlib.h"
#include "syscall.h"
#include "window.h"

#define DISPLAY_PATH "/bin/display.elf"

/* Set 1 scancodes. */
#define KEY_CODE_ESCAPE 0x01
#define KEY_CODE_Q      0x10

/* How many times running a program's output is taken before drawing. */
#define DISPLAY_READ_ROUNDS 64

static app_t display_apps[APPS_MAX];

/* How long a wait for the mouse lasts before the keys are looked at. */
#define DISPLAY_KEY_POLL_MS 20

/*
 * Redrawn around every change. A scaled QEMU window leaves a thin line
 * of the old picture at the edge of what was written; with the margin
 * that edge only ever falls on pixels that did not change.
 */
#define DISPLAY_DAMAGE_MARGIN 4

/* The top bar and its line: title bars stay below them. */
#define DISPLAY_TOP 34

static void display_add_windows(desktop_t* desktop, int width, int height)
{
    static const window_t welcome = {
        {640, 480, 360, 160},
        "Welcome",
        {"Shell and Editor at the", "top open more windows.", "X closes one."},
        0,
    };

    desktop_init(desktop, (rect_t){0, DISPLAY_TOP, width, height - DISPLAY_TOP});
    desktop_add(desktop, welcome);
}

/* Starts a program in a new window. Returns the part of the screen to redraw. */
static rect_t display_open(desktop_t* desktop, int button)
{
    char* shell[] = {"sh", 0};
    char* editor[] = {"edit", 0};
    int slot = 0;

    while (slot < APPS_MAX && display_apps[slot].used)
    {
        ++slot;
    }

    if (slot == APPS_MAX || desktop->count == WINDOW_MAX)
    {
        return (rect_t){0, 0, 0, 0};
    }

    app_t* app = &display_apps[slot];

    if (app->pixels == 0)
    {
        app->pixels = malloc(APPS_WIDTH * APPS_HEIGHT * sizeof(*app->pixels));
    }

    if (app->pixels == 0)
    {
        return (rect_t){0, 0, 0, 0};
    }

    apps_clear(app);
    app->id =
        button == PAINT_BUTTON_SHELL
            ? sys_window_start("/bin/sh.elf", shell, SCREEN_POINT(APPS_WIDTH, APPS_HEIGHT))
            : sys_window_start("/bin/edit.elf", editor, SCREEN_POINT(APPS_WIDTH, APPS_HEIGHT));

    if (app->id <= 0)
    {
        return (rect_t){0, 0, 0, 0};
    }

    app->used = 1;

    /* Each a step further in, so none hides another. */
    window_t window = {
        {48 + slot * 72, 48 + slot * 40, APPS_WIDTH + 2, APPS_HEIGHT + WINDOW_TITLE_HEIGHT + 1},
        button == PAINT_BUTTON_SHELL ? "Shell" : "Editor",
        {0},
        slot + 1,
    };
    rect_t damage = window.frame;

    if (desktop->count != 0)
    {
        damage = rect_union(damage, desktop->windows[desktop->count - 1].frame);
    }

    desktop_add(desktop, window);

    return damage;
}

static rect_t display_app_rect(const desktop_t* desktop, int app)
{
    for (int i = 0; i < desktop->count; ++i)
    {
        if (desktop->windows[i].app == app)
        {
            return desktop->windows[i].frame;
        }
    }

    return (rect_t){0, 0, 0, 0};
}

/* Takes what the programs printed and drew, and drops those that ended. */
static rect_t display_read_apps(desktop_t* desktop)
{
    rect_t damage = {0, 0, 0, 0};
    window_event_t event;

    for (int i = 0; i < APPS_MAX; ++i)
    {
        app_t* app = &display_apps[i];
        int result = 0;
        int changed = 0;

        /* A program with a full queue gets to go on while this yields. */
        for (int round = 0; app->used && round < DISPLAY_READ_ROUNDS; ++round)
        {
            int taken = 0;

            while (taken < 256 && (result = sys_window_read(app->id, &event)) == 1)
            {
                apps_apply(app, &event);
                ++taken;
            }

            changed |= taken != 0;

            if (taken == 0)
            {
                break;
            }

            sys_yield();
        }

        if (changed)
        {
            damage = rect_union(damage, display_app_rect(desktop, i + 1));
        }

        if (app->used && result == SYSCALL_WINDOW_ENDED)
        {
            app->used = 0;
            damage = rect_union(damage, desktop_remove(desktop, i + 1));
        }
    }

    return damage;
}

/* Copies the clipped part of the canvas to the screen. */
static void display_present(const screen_map_t* screen, const canvas_t* canvas)
{
    rect_t clip = canvas->clip;

    for (int y = clip.y; y < clip.y + clip.height; ++y)
    {
        uint32_t* to =
            (uint32_t*)(uintptr_t)(screen->pixels + (uint32_t)y * screen->pitch) + clip.x;
        const uint32_t* from = &canvas->pixels[y * canvas->width + clip.x];

        memcpy(to, from, (uint32_t)clip.width * sizeof(*to));
    }
}

static void display_update(const screen_map_t* screen, canvas_t* canvas, const desktop_t* desktop,
                           const mouse_info_t* mouse, rect_t damage)
{
    if (rect_empty(damage))
    {
        return;
    }

    rect_t wider = {damage.x - DISPLAY_DAMAGE_MARGIN, damage.y - DISPLAY_DAMAGE_MARGIN,
                    damage.width + 2 * DISPLAY_DAMAGE_MARGIN,
                    damage.height + 2 * DISPLAY_DAMAGE_MARGIN};

    canvas->clip = rect_intersect(wider, (rect_t){0, 0, canvas->width, canvas->height});

    if (!rect_empty(canvas->clip))
    {
        paint_desktop(canvas, desktop, display_apps, mouse->x, mouse->y);
        display_present(screen, canvas);
    }
}

static rect_t display_pointer_rect(const mouse_info_t* mouse)
{
    return (rect_t){mouse->x, mouse->y, PAINT_POINTER_WIDTH, PAINT_POINTER_HEIGHT};
}

/* Ends the programs and waits a little for them, so none is left behind. */
static void display_close_apps(void)
{
    window_event_t event;

    for (int i = 0; i < APPS_MAX; ++i)
    {
        app_t* app = &display_apps[i];

        if (!app->used)
        {
            continue;
        }

        sys_window_close(app->id);

        for (int tries = 0; tries < 100; ++tries)
        {
            if (sys_window_read(app->id, &event) == SYSCALL_WINDOW_ENDED)
            {
                break;
            }

            sys_sleep(5);
        }
    }
}

/*
 * Passes the keys waiting to the program in front. Returns 0 if one of
 * them leaves the desktop.
 */
static int display_keys(const desktop_t* desktop)
{
    uint32_t event;
    int stay = 1;

    while ((event = sys_wait_key(0)) != 0)
    {
        int pressed = !(KEY_EVENT_FLAGS(event) & KEY_RELEASED);
        int app = desktop_focused_app(desktop);

        if (pressed && KEY_EVENT_CODE(event) == KEY_CODE_Q && (KEY_EVENT_FLAGS(event) & KEY_CTRL))
        {
            stay = 0;
        }
        else if (app != 0)
        {
            sys_window_key(display_apps[app - 1].id, event);
        }
        else if (pressed && KEY_EVENT_CODE(event) == KEY_CODE_ESCAPE)
        {
            stay = 0;
        }
    }

    return stay;
}

static void display_run(const screen_map_t* screen, canvas_t* canvas)
{
    desktop_t desktop;
    mouse_info_t mouse;
    rect_t all = {0, 0, canvas->width, canvas->height};
    uint32_t held = 0;
    int leaving = 0;

    display_add_windows(&desktop, canvas->width, canvas->height);
    display_open(&desktop, PAINT_BUTTON_SHELL);
    sys_wait_mouse(&mouse, 0);
    display_update(screen, canvas, &desktop, &mouse, all);

    while (!leaving && display_keys(&desktop))
    {
        rect_t pointer = display_pointer_rect(&mouse);
        rect_t damage = display_read_apps(&desktop);
        uint32_t wait = DISPLAY_KEY_POLL_MS;

        /* Every event counts for the windows; the screen is drawn once. */
        while (sys_wait_mouse(&mouse, wait) > 0)
        {
            int pressed = (mouse.buttons & ~held & SYSCALL_MOUSE_LEFT) != 0;
            int button = pressed ? paint_button_at(canvas->width, mouse.x, mouse.y) : 0;

            held = mouse.buttons;
            damage = rect_union(damage, desktop_mouse(&desktop, mouse.x, mouse.y, mouse.buttons));

            if (desktop.close_app != 0)
            {
                sys_window_close(display_apps[desktop.close_app - 1].id);
            }

            if (button == PAINT_BUTTON_EXIT)
            {
                leaving = 1;
            }
            else if (button != 0)
            {
                damage = rect_union(damage, display_open(&desktop, button));
            }

            wait = 0;
        }

        if (wait == 0)
        {
            damage = rect_union(damage, rect_union(pointer, display_pointer_rect(&mouse)));
        }

        display_update(screen, canvas, &desktop, &mouse, damage);
    }

    display_close_apps();
}

/* Returns 0, or the number of the first check that failed. */
static int display_selftest(const screen_map_t* screen)
{
    screen_map_t again;
    mouse_info_t mouse = {-1, -1, 0};
    char* child[] = {"display", "--busy", 0};
    int code = -1;

    if (screen->width == 0 || screen->height == 0 || screen->pitch < screen->width * 4)
    {
        return 1;
    }

    /* The last pixel: reachable, and written back as it was. */
    volatile uint32_t* last =
        (uint32_t*)(uintptr_t)(screen->pixels + (screen->height - 1) * screen->pitch) +
        screen->width - 1;

    *last = *last;

    if (sys_screen_map(&again) != 0 || again.pixels != screen->pixels)
    {
        return 2;
    }

    if (sys_run(DISPLAY_PATH, child, &code) != 0 || code != 0)
    {
        return 3;
    }

    /* A real mouse may move meanwhile, so only the range is checked. */
    sys_wait_mouse(&mouse, 0);

    if (mouse.x < 0 || mouse.y < 0 || (uint32_t)mouse.x >= screen->width ||
        (uint32_t)mouse.y >= screen->height)
    {
        return 4;
    }

    return 0;
}

int main(int argc, char** argv)
{
    const char* option = argc > 1 ? argv[1] : "";

    /* These need no screen. */
    if (strcmp(option, "--windows") == 0)
    {
        return selftest_windows();
    }

    if (strcmp(option, "--apps") == 0)
    {
        return selftest_apps();
    }

    screen_map_t screen;
    int error = sys_screen_map(&screen);

    if (strcmp(option, "--busy") == 0)
    {
        return error == SYSCALL_ERROR_BUSY ? 0 : 1;
    }

    if (error != 0)
    {
        puts("display: cannot get the screen");
        return 1;
    }

    if (strcmp(option, "--selftest") == 0)
    {
        return display_selftest(&screen);
    }

    if (strcmp(option, "--badwrite") == 0)
    {
        /* Ends the process: the kernel must not read the screen as memory. */
        sys_write((const char*)(uintptr_t)screen.pixels, 4);
        return 1;
    }

    if (strcmp(option, "--badmouse") == 0)
    {
        /* Ends the process: that is not the program's memory. */
        sys_wait_mouse((mouse_info_t*)0xC0100000, 0);
        return 1;
    }

    canvas_t canvas = {0, (int)screen.width, (int)screen.height, {0, 0, 0, 0}};

    canvas.pixels = malloc(screen.width * screen.height * sizeof(*canvas.pixels));

    if (canvas.pixels == 0)
    {
        puts("display: not enough memory");
        return 1;
    }

    display_run(&screen, &canvas);

    return 0;
}
