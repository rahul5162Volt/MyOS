#include "home.h"

#include "screen_kit.h"
#include "processes.h"
#include "keyboard.h"

#include "calculator/calculator.h"
#include "editor/editor_app.h"
#include "diagnostics/kernel_test.h"
#include "process/process.h"
#include "sched/thread.h"
#include "time/timer.h"

#include "font.h"
#include "framebuffer.h"
#include "io.h"
#include "kprintf.h"
#include "memory.h"
#include "video_info.h"

#define HOME_SPLASH_MINIMUM_MS 1500

#define HOME_BAR_X      262
#define HOME_BAR_WIDTH  500

#define HOME_MENU_X     48
#define HOME_MENU_Y     112
#define HOME_MENU_WIDTH 300
#define HOME_ROW_HEIGHT 56

#define HOME_PANEL_X    420
#define HOME_PANEL_Y    112
#define HOME_PANEL_WIDTH 556

typedef enum
{
    HOME_EDITOR,
    HOME_CALCULATOR,
    HOME_PROCESSES,
    HOME_DIAGNOSTICS,
    HOME_RESTART,
    HOME_ITEM_COUNT
} home_item_t;

static const char* const home_items[HOME_ITEM_COUNT] = {
    "Editor", "Calculator", "Processes", "Diagnostics", "Restart"
};

static uint32_t home_tests_total;
static uint32_t home_tests_failed;

static void home_splash_progress(uint32_t done, uint32_t total)
{
    kit_line_t line;

    framebuffer_fill_rect(HOME_BAR_X, 420,
                          (uint16_t)(HOME_BAR_WIDTH * done / total), 16,
                          KIT_ACCENT);

    kit_line_clear(&line);
    kit_line_text(&line, "Running self-tests ");
    kit_line_number(&line, done);
    kit_line_text(&line, " / ");
    kit_line_number(&line, total);

    kit_text(HOME_BAR_X, 452, HOME_BAR_WIDTH, line.text,
             KIT_DIM, KIT_BACKGROUND, 1);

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

static void home_draw_item(uint32_t index, int selected)
{
    uint16_t y = (uint16_t)(HOME_MENU_Y + index * HOME_ROW_HEIGHT);
    uint32_t background = selected ? KIT_ACCENT : KIT_BACKGROUND;

    framebuffer_fill_rect(HOME_MENU_X, y, HOME_MENU_WIDTH, 44, background);
    font_draw_string_scaled(HOME_MENU_X + 20, (uint16_t)(y + 6),
                            home_items[index], KIT_TEXT, 2);
}

static void home_panel_line(uint32_t row, const char* label,
                            const char* value, uint32_t color)
{
    uint16_t y = (uint16_t)(HOME_PANEL_Y + row * 48);

    kit_text(HOME_PANEL_X + 24, y, 200, label, KIT_DIM, KIT_BAR, 2);
    kit_text(HOME_PANEL_X + 236, y, HOME_PANEL_WIDTH - 248, value,
             color, KIT_BAR, 2);
}

/* The part of the panel that changes while the screen is up. */
static void home_draw_status(void)
{
    uint32_t total = memory_get_total_pages();
    uint32_t used = total - memory_get_free_pages();
    uint16_t width = (uint16_t)((uint64_t)(HOME_PANEL_WIDTH - 48) *
                                used / (total ? total : 1));
    kit_line_t line;

    /* Always show a sliver, so the bar never looks broken. */
    if (width < 4)
    {
        width = 4;
    }

    framebuffer_fill_rect(HOME_PANEL_X + 24, HOME_PANEL_Y + 92,
                          HOME_PANEL_WIDTH - 48, 16, KIT_BACKGROUND);
    framebuffer_fill_rect(HOME_PANEL_X + 24, HOME_PANEL_Y + 92,
                          width, 16, KIT_ACCENT);

    kit_line_clear(&line);
    kit_line_number(&line, used / 256);
    kit_line_text(&line, " / ");
    kit_line_number(&line, total / 256);
    kit_line_text(&line, " MB");
    home_panel_line(1, "Memory", line.text, KIT_TEXT);

    kit_line_clear(&line);
    kit_line_number(&line, process_count());
    home_panel_line(3, "Processes", line.text, KIT_TEXT);

    kit_line_clear(&line);
    kit_line_number(&line, scheduler_thread_count());
    home_panel_line(4, "Threads", line.text, KIT_TEXT);
}

static void home_draw(uint32_t selected)
{
    const video_info_t* video = (const video_info_t*)VIDEO_INFO_ADDRESS;
    kit_line_t line;

    kit_frame(KIT_VERSION, "Up/Down select   Enter open");

    for (uint32_t i = 0; i < HOME_ITEM_COUNT; ++i)
    {
        home_draw_item(i, i == selected);
    }

    framebuffer_fill_rect(HOME_PANEL_X, HOME_PANEL_Y - 16,
                          HOME_PANEL_WIDTH, 352, KIT_BAR);
    kit_text(HOME_PANEL_X + 24, HOME_PANEL_Y, 200, "System",
             KIT_TEXT, KIT_BAR, 2);

    home_draw_status();

    kit_line_clear(&line);
    kit_line_number(&line, video->width);
    kit_line_text(&line, " x ");
    kit_line_number(&line, video->height);
    home_panel_line(5, "Screen", line.text, KIT_TEXT);

    kit_line_clear(&line);
    kit_line_number(&line, home_tests_total - home_tests_failed);
    kit_line_text(&line, " / ");
    kit_line_number(&line, home_tests_total);
    kit_line_text(&line, " passed");
    home_panel_line(6, "Self-tests", line.text,
                    home_tests_failed ? KIT_BAD : KIT_GOOD);
}

static void home_restart(void)
{
    static const struct __attribute__((packed))
    {
        uint16_t limit;
        uint32_t base;
    } empty_idt = { 0, 0 };

    kprintf("Restarting\n");
    __asm__ volatile ("cli");

    /* Ask the keyboard controller to pulse the CPU reset line. */
    for (uint32_t i = 0; i < 100000 && (inb(0x64) & 0x02); ++i)
    {
    }

    outb(0x64, 0xFE);

    for (volatile uint32_t i = 0; i < 1000000; ++i)
    {
    }

    /* No reset: a fault with no IDT resets the CPU. */
    __asm__ volatile ("lidt %0; int3" : : "m"(empty_idt));

    for (;;)
    {
        __asm__ volatile ("hlt");
    }
}

static void home_open(home_item_t item)
{
    switch (item)
    {
        case HOME_EDITOR:      editor_run();      break;
        case HOME_CALCULATOR:  calculator_run();  break;
        case HOME_PROCESSES:   processes_run();   break;
        case HOME_DIAGNOSTICS: kernel_test_show(); break;
        case HOME_RESTART:     home_restart();    break;
        default:                                  break;
    }
}

void home_run(void)
{
    uint32_t selected = 0;

    home_splash();

    if (home_tests_failed != 0)
    {
        selected = HOME_DIAGNOSTICS;
        kernel_test_show();
    }

    home_draw(selected);
    kprintf("Home screen ready\n");

    for (;;)
    {
        unsigned char key = kit_wait_key();
        uint32_t previous = selected;

        if (keyboard_is_arrow_up(key))
        {
            selected = (selected + HOME_ITEM_COUNT - 1) % HOME_ITEM_COUNT;
        }
        else if (keyboard_is_arrow_down(key))
        {
            selected = (selected + 1) % HOME_ITEM_COUNT;
        }
        else if (keyboard_is_enter(key))
        {
            home_open((home_item_t)selected);
            home_draw(selected);
        }
        else if (key == 0)
        {
            kit_draw_uptime();
            home_draw_status();
        }

        if (selected != previous)
        {
            home_draw_item(previous, 0);
            home_draw_item(selected, 1);
        }
    }
}
