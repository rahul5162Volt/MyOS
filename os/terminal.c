#include "terminal.h"

#include <stdint.h>

#include "console/app_window.h"
#include "console/console.h"
#include "console/screen.h"
#include "font.h"
#include "framebuffer.h"
#include "keyboard.h"
#include "process/program.h"
#include "screen_kit.h"
#include "string.h"
#include "time/timer.h"

#define TERMINAL_X 32
#define TERMINAL_Y 88
/* How far font_draw_string moves per character, spacing included. */
#define TERMINAL_ADVANCE    10
#define TERMINAL_WIDTH      (CONSOLE_COLUMNS * TERMINAL_ADVANCE)
#define TERMINAL_REFRESH_MS 20

#define TERMINAL_SHELL "/bin/sh.elf"

/* What is on the screen, so that only changed lines are drawn again. */
static char terminal_shown[CONSOLE_LINES][CONSOLE_COLUMNS + 1];
static uint32_t terminal_cursor_line;
static uint32_t terminal_cursor_column;

static void terminal_draw_line(uint32_t index)
{
    uint16_t y = (uint16_t)(TERMINAL_Y + index * FONT_CELL_HEIGHT);

    framebuffer_fill_rect(TERMINAL_X, y, TERMINAL_WIDTH + TERMINAL_ADVANCE, FONT_CELL_HEIGHT,
                          KIT_BACKGROUND);
    font_draw_string(TERMINAL_X, y, terminal_shown[index], KIT_TEXT);
}

static void terminal_draw_frame(void)
{
    kit_frame("Shell", "help: list commands   exit: back to the menu");
    memset(terminal_shown, 0, sizeof(terminal_shown));
}

static void terminal_refresh(void)
{
    uint32_t line = 0;
    uint32_t column = 0;

    console_cursor(&line, &column);

    if (screen_taken())
    {
        return;
    }

    if (screen_take_damage())
    {
        /* A program drew over the screen: all of it again. */
        terminal_draw_frame();
    }

    int moved = line != terminal_cursor_line || column != terminal_cursor_column;

    for (uint32_t i = 0; i < CONSOLE_LINES; ++i)
    {
        /* A program may print meanwhile; the next refresh catches up. */
        int changed = strcmp(terminal_shown[i], console_line(i)) != 0;

        if (changed)
        {
            strlcpy(terminal_shown[i], console_line(i), sizeof(terminal_shown[i]));
        }

        if (changed || (moved && (i == line || i == terminal_cursor_line)))
        {
            terminal_draw_line(i);

            if (i == line)
            {
                framebuffer_fill_rect((uint16_t)(TERMINAL_X + column * TERMINAL_ADVANCE),
                                      (uint16_t)(TERMINAL_Y + (i + 1) * FONT_CELL_HEIGHT - 3),
                                      FONT_CELL_WIDTH, 2, KIT_ACCENT);
            }
        }
    }

    terminal_cursor_line = line;
    terminal_cursor_column = column;
}

void terminal_run(void)
{
    process_t* shell = 0;
    uint64_t second = 0;

    console_clear();
    screen_take_damage();
    terminal_draw_frame();
    keyboard_flush();

    if (program_start(TERMINAL_SHELL, &shell) != 0)
    {
        kit_text(TERMINAL_X, TERMINAL_Y, TERMINAL_WIDTH,
                 "Cannot start " TERMINAL_SHELL ". Is the disk with the programs attached?",
                 KIT_BAD, KIT_BACKGROUND, 1);
        kit_text(TERMINAL_X, TERMINAL_Y + 2 * FONT_CELL_HEIGHT, TERMINAL_WIDTH,
                 "Press Esc to go back.", KIT_DIM, KIT_BACKGROUND, 1);

        while (kit_wait_key() != KIT_KEY_ESCAPE)
        {
            kit_draw_clock();
        }

        return;
    }

    while (shell->live_threads != 0)
    {
        terminal_refresh();

        if (timer_uptime_ms() / 1000 != second)
        {
            second = timer_uptime_ms() / 1000;

            if (!screen_taken())
            {
                kit_draw_clock();
            }
        }

        timer_sleep_ms(TERMINAL_REFRESH_MS);
    }

    process_wait(shell, 0);
    app_window_sweep();
    keyboard_flush();
}
