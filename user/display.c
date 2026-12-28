/*
 * The start of the display server: it takes the screen and draws the
 * empty desktop. Windows and the mouse come with the window manager.
 * A key press gives the screen back.
 *
 * The kernel diagnostics run it as `display --selftest`, which changes
 * nothing on the screen, and `display --badwrite`, which must fault.
 */

#include <stdint.h>

#include "lib/string.h"
#include "stdio.h"
#include "syscall.h"

#define DISPLAY_PATH "/bin/display.elf"

/* The home screen's colors (screen_kit.h). */
#define DISPLAY_BACKGROUND 0x00141B26
#define DISPLAY_BAR        0x001D2736
#define DISPLAY_ACCENT     0x002F7DD1
#define DISPLAY_TEXT       0x00FFFFFF

#define DISPLAY_BAR_HEIGHT 32

static void display_fill(const screen_map_t* screen, uint32_t x, uint32_t y, uint32_t width,
                         uint32_t height, uint32_t color)
{
    for (uint32_t row = y; row < y + height && row < screen->height; ++row)
    {
        uint32_t* pixel = (uint32_t*)(screen->pixels + row * screen->pitch);

        for (uint32_t column = x; column < x + width && column < screen->width; ++column)
        {
            pixel[column] = color;
        }
    }
}

static void display_desktop(const screen_map_t* screen)
{
    display_fill(screen, 0, 0, screen->width, screen->height, DISPLAY_BACKGROUND);
    display_fill(screen, 0, 0, screen->width, DISPLAY_BAR_HEIGHT, DISPLAY_BAR);
    display_fill(screen, 0, DISPLAY_BAR_HEIGHT, screen->width, 2, DISPLAY_ACCENT);
    sys_draw_text(SCREEN_POINT(16, 8), "MyOS desktop", DISPLAY_TEXT, 1);
    sys_draw_text(SCREEN_POINT(16, screen->height - 32), "Press any key to return", DISPLAY_TEXT,
                  1);
}

static void display_wait_press(void)
{
    while (KEY_EVENT_FLAGS(sys_read_key()) & KEY_RELEASED)
    {
    }
}

/* Returns 0, or the number of the first check that failed. */
static int display_selftest(const screen_map_t* screen)
{
    screen_map_t again;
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

    return 0;
}

int main(int argc, char** argv)
{
    screen_map_t screen;
    int error = sys_screen_map(&screen);

    if (argc > 1 && strcmp(argv[1], "--busy") == 0)
    {
        return error == SYSCALL_ERROR_BUSY ? 0 : 1;
    }

    if (error != 0)
    {
        puts("display: cannot get the screen");
        return 1;
    }

    if (argc > 1 && strcmp(argv[1], "--selftest") == 0)
    {
        return display_selftest(&screen);
    }

    if (argc > 1 && strcmp(argv[1], "--badwrite") == 0)
    {
        /* Ends the process: the kernel must not read the screen as memory. */
        sys_write((const char*)screen.pixels, 4);
        return 1;
    }

    display_desktop(&screen);
    display_wait_press();

    return 0;
}
