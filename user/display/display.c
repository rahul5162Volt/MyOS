/*
 * The display server: it takes the screen and runs the window manager.
 * Windows move by their title bars; Esc gives the screen back. Apps
 * don't run in the windows yet.
 *
 * The kernel diagnostics run it as `display --selftest` and
 * `display --windows`, which change nothing on the screen, and as
 * `display --badwrite` and `display --badmouse`, which must fault.
 */

#include <stdint.h>

#include "lib/string.h"
#include "paint.h"
#include "selftest.h"
#include "stdio.h"
#include "stdlib.h"
#include "syscall.h"
#include "window.h"

#define DISPLAY_PATH "/bin/display.elf"

/* Set 1 scancode. */
#define KEY_CODE_ESCAPE 0x01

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
    static const window_t windows[] = {
        {{96, 96, 360, 180},
         "Welcome",
         {"This is the MyOS desktop.", "Click a window to", "bring it to the front."}},
        {{320, 220, 360, 160}, "Mouse", {"Hold the left button", "on a title bar and", "move."}},
        {{560, 360, 340, 140}, "Next", {"The shell and editor", "will run in windows."}},
    };

    desktop_init(desktop, (rect_t){0, DISPLAY_TOP, width, height - DISPLAY_TOP});

    for (uint32_t i = 0; i < sizeof(windows) / sizeof(windows[0]); ++i)
    {
        desktop_add(desktop, windows[i]);
    }
}

/* Copies the clipped part of the canvas to the screen. */
static void display_present(const screen_map_t* screen, const canvas_t* canvas)
{
    rect_t clip = canvas->clip;

    for (int y = clip.y; y < clip.y + clip.height; ++y)
    {
        uint32_t* to = (uint32_t*)(screen->pixels + (uint32_t)y * screen->pitch) + clip.x;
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
        paint_desktop(canvas, desktop, mouse->x, mouse->y);
        display_present(screen, canvas);
    }
}

static rect_t display_pointer_rect(const mouse_info_t* mouse)
{
    return (rect_t){mouse->x, mouse->y, PAINT_POINTER_WIDTH, PAINT_POINTER_HEIGHT};
}

/* Whether Esc was pressed; takes every key waiting. */
static int display_escape_pressed(void)
{
    uint32_t event;
    int pressed = 0;

    while ((event = sys_wait_key(0)) != 0)
    {
        if (KEY_EVENT_CODE(event) == KEY_CODE_ESCAPE && !(KEY_EVENT_FLAGS(event) & KEY_RELEASED))
        {
            pressed = 1;
        }
    }

    return pressed;
}

static void display_run(const screen_map_t* screen, canvas_t* canvas)
{
    desktop_t desktop;
    mouse_info_t mouse;
    rect_t all = {0, 0, canvas->width, canvas->height};

    display_add_windows(&desktop, canvas->width, canvas->height);
    sys_wait_mouse(&mouse, 0);
    display_update(screen, canvas, &desktop, &mouse, all);

    while (!display_escape_pressed())
    {
        rect_t pointer = display_pointer_rect(&mouse);
        rect_t damage = {0, 0, 0, 0};
        uint32_t wait = DISPLAY_KEY_POLL_MS;

        /* Every event counts for the windows; the screen is drawn once. */
        while (sys_wait_mouse(&mouse, wait) > 0)
        {
            damage = rect_union(damage, desktop_mouse(&desktop, mouse.x, mouse.y, mouse.buttons));
            wait = 0;
        }

        if (wait == 0)
        {
            damage = rect_union(damage, rect_union(pointer, display_pointer_rect(&mouse)));
            display_update(screen, canvas, &desktop, &mouse, damage);
        }
    }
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
        (uint32_t*)(screen->pixels + (screen->height - 1) * screen->pitch) + screen->width - 1;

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

    /* Needs no screen. */
    if (strcmp(option, "--windows") == 0)
    {
        return selftest_windows();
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
        sys_write((const char*)screen.pixels, 4);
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
