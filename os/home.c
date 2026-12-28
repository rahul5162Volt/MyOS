#include "home.h"

#include "screen_kit.h"
#include "processes.h"
#include "terminal.h"
#include "keyboard.h"

#include "calculator/calculator.h"
#include "menu.h"
#include "process/program.h"
#include "string.h"
#include "diagnostics/kernel_test.h"
#include "process/process.h"
#include "cpu/reboot.h"
#include "sched/thread.h"
#include "time/timer.h"

#include "font.h"
#include "framebuffer.h"
#include "kprintf.h"

#define HOME_SPLASH_MINIMUM_MS 1500

#define HOME_BAR_X     262
#define HOME_BAR_WIDTH 500

/* Set 1 scancodes. */
#define HOME_KEY_D 0x20
#define HOME_KEY_R 0x13

static uint32_t home_tests_total;
static uint32_t home_tests_failed;

static void home_splash_progress(uint32_t done, uint32_t total)
{
    kit_line_t line;

    framebuffer_fill_rect(HOME_BAR_X, 420, (uint16_t)(HOME_BAR_WIDTH * done / total), 16,
                          KIT_ACCENT);

    kit_line_clear(&line);
    kit_line_text(&line, "Running self-tests ");
    kit_line_number(&line, done);
    kit_line_text(&line, " / ");
    kit_line_number(&line, total);

    kit_text(HOME_BAR_X, 452, HOME_BAR_WIDTH, line.text, KIT_DIM, KIT_BACKGROUND, 1);

    home_tests_total = total;
}

static void home_splash(void)
{
    uint64_t start = timer_uptime_ms();

    framebuffer_clear(KIT_BACKGROUND);
    font_draw_string_scaled(394, 260, "MyOS", KIT_TEXT, 6);
    framebuffer_fill_rect(HOME_BAR_X, 420, HOME_BAR_WIDTH, 16, KIT_BAR);

    home_tests_failed = kernel_test_run(home_splash_progress);

    /* The tests are quick; keep the splash up long enough to be seen. */
    uint64_t shown = timer_uptime_ms() - start;

    if (shown < HOME_SPLASH_MINIMUM_MS)
    {
        timer_sleep_ms((uint32_t)(HOME_SPLASH_MINIMUM_MS - shown));
    }
}

#ifndef MYOS_NO_USER_PROGRAMS

static void home_open(uint32_t row)
{
    switch (row)
    {
        case MENU_SHELL_ROW:
            terminal_run();
            break;
        case MENU_CALCULATOR_ROW:
            calculator_run();
            break;
        case MENU_PROCESSES_ROW:
            processes_run();
            break;
        case MENU_DIAGNOSTICS_ROW:
            kernel_test_show();
            break;
        default:
            break;
    }
}

/*
 * Runs the menu program until it ends. Returns the row whose screen it
 * asks for, or -1 if it could not run or ended some other way.
 */
static int home_menu(uint32_t selected)
{
    char arguments[64];
    uint32_t size = 0;
    process_t* menu = 0;
    int code = 0;

    const uint32_t values[] = {selected, home_tests_total - home_tests_failed, home_tests_total};

    size += (uint32_t)strlcpy(arguments, "menu", sizeof(arguments)) + 1;

    for (uint32_t i = 0; i < 3; ++i)
    {
        kit_line_t line;

        kit_line_clear(&line);
        kit_line_number(&line, values[i]);
        size += (uint32_t)strlcpy(&arguments[size], line.text, sizeof(arguments) - size) + 1;
    }

    keyboard_flush();

    if (program_start_args(MENU_PROGRAM, arguments, 4, size, &menu) != 0)
    {
        return -1;
    }

    process_wait(menu, &code);

    return code >= MENU_EXIT && code < MENU_EXIT + MENU_ITEM_COUNT ? code - MENU_EXIT : -1;
}

#endif

#ifdef MYOS_NO_USER_PROGRAMS

/* Set 1 scancodes. */
#define HOME_KEY_C 0x2E
#define HOME_KEY_P 0x19

/* Until programs run (#100): the screens that are part of the kernel. */
static __attribute__((noreturn)) void home_kernel_only(void)
{
    kprintf("Home screen ready\n");

    for (;;)
    {
        kit_frame(KIT_VERSION, "C calculator  P processes  D tests  R restart");
        kit_text(48, 112, 900, "64-bit kernel", KIT_ACCENT, KIT_BACKGROUND, 2);
        kit_text(48, 160, 900, "Programs come in the next step.", KIT_TEXT, KIT_BACKGROUND, 2);
        kit_text(48, 208, 900, home_tests_failed == 0 ? "Self-tests passed." : "Self-tests FAILED.",
                 home_tests_failed == 0 ? KIT_TEXT : KIT_BAD, KIT_BACKGROUND, 2);

        unsigned char key = 0;

        while (key != HOME_KEY_C && key != HOME_KEY_P && key != HOME_KEY_D && key != HOME_KEY_R)
        {
            key = kit_wait_key();

            if (key == 0)
            {
                kit_draw_clock();
            }
        }

        if (key == HOME_KEY_C)
        {
            calculator_run();
        }
        else if (key == HOME_KEY_P)
        {
            processes_run();
        }
        else if (key == HOME_KEY_D)
        {
            kernel_test_show();
        }
        else
        {
            cpu_reboot();
        }
    }
}

#else

/* The menu is on the boot disk; without it the tests and Restart still work. */
static void home_without_menu(void)
{
    kit_frame(KIT_VERSION, "Enter try again   D diagnostics   R restart");
    kit_text(48, 112, 900, "Cannot run " MENU_PROGRAM ".", KIT_BAD, KIT_BACKGROUND, 2);
    kit_text(48, 160, 900, "The disk has no readable /bin folder.", KIT_TEXT, KIT_BACKGROUND, 2);
    kprintf("Home screen: cannot run " MENU_PROGRAM "\n");

    for (;;)
    {
        unsigned char key = kit_wait_key();

        if (keyboard_is_enter(key))
        {
            return;
        }

        if (key == HOME_KEY_D)
        {
            kernel_test_show();
            return;
        }

        if (key == HOME_KEY_R)
        {
            cpu_reboot();
        }

        if (key == 0)
        {
            kit_draw_clock();
        }
    }
}

#endif

void home_run(void)
{
#ifdef MYOS_NO_USER_PROGRAMS
    home_splash();

    if (home_tests_failed != 0)
    {
        kernel_test_show();
    }

    home_kernel_only();
#else
    uint32_t selected = MENU_SHELL_ROW;

    home_splash();

    if (home_tests_failed != 0)
    {
        selected = MENU_DIAGNOSTICS_ROW;
        kernel_test_show();
    }

    for (;;)
    {
        int row = home_menu(selected);

        if (row < 0)
        {
            home_without_menu();
        }
        else
        {
            selected = (uint32_t)row;
            home_open(selected);
        }
    }
#endif
}
