/*
 * The home screen's menu. The kernel starts it with the highlighted row
 * and the self-test results:  menu <row> <passed> <total>
 *
 * The editor and Restart are done here. For a screen that is still in
 * the kernel the program ends with MENU_EXIT + its row.
 */

#include <stdint.h>

#include "framebuffer.h"
#include "menu.h"
#include "screen_kit.h"
#include "stdio.h"
#include "stdlib.h"
#include "syscall.h"

#define MENU_X     48
#define MENU_Y     112
#define MENU_WIDTH 300
#define ROW_HEIGHT 56

#define PANEL_X     420
#define PANEL_Y     112
#define PANEL_WIDTH 556

/* Set 1 scancodes. */
#define CODE_ENTER 0x1C
#define CODE_UP    0x48
#define CODE_DOWN  0x50

static const char* const items[MENU_ITEM_COUNT] = {"Shell",     "Editor",      "Calculator",
                                                   "Processes", "Diagnostics", "Restart"};

static uint32_t tests_passed;
static uint32_t tests_total;

static void draw_item(uint32_t index, int selected)
{
    uint16_t y = (uint16_t)(MENU_Y + index * ROW_HEIGHT);

    framebuffer_fill_rect(MENU_X, y, MENU_WIDTH, 44, selected ? KIT_ACCENT : KIT_BACKGROUND);
    sys_draw_text(SCREEN_POINT(MENU_X + 20, y + 6), items[index], KIT_TEXT, 2);
}

static void panel_line(uint32_t row, const char* label, const char* value, uint32_t color)
{
    uint16_t y = (uint16_t)(PANEL_Y + row * 48);

    kit_text(PANEL_X + 24, y, 200, label, KIT_DIM, KIT_BAR, 2);
    kit_text(PANEL_X + 236, y, PANEL_WIDTH - 248, value, color, KIT_BAR, 2);
}

/* The part of the panel that changes while the screen is up. */
static void draw_status(void)
{
    memory_info_t memory = {0, 0};
    system_info_t system = {0, 0, 0};
    process_info_t process;
    uint32_t processes = 0;
    char text[48];

    sys_memory_info(&memory);
    sys_system_info(&system);

    while (sys_process_info(processes, &process) == 1)
    {
        ++processes;
    }

    uint32_t used = memory.total_kb - memory.free_kb;
    uint32_t total = memory.total_kb ? memory.total_kb : 1;
    uint32_t width = (uint32_t)((uint64_t)(PANEL_WIDTH - 48) * used / total);

    /* Always show a sliver, so the bar never looks broken. */
    if (width < 4)
    {
        width = 4;
    }

    framebuffer_fill_rect(PANEL_X + 24, PANEL_Y + 92, PANEL_WIDTH - 48, 16, KIT_BACKGROUND);
    framebuffer_fill_rect(PANEL_X + 24, PANEL_Y + 92, (uint16_t)width, 16, KIT_ACCENT);

    snprintf(text, sizeof(text), "%u / %u MB", (unsigned)(used / 1024),
             (unsigned)(memory.total_kb / 1024));
    panel_line(1, "Memory", text, KIT_TEXT);

    snprintf(text, sizeof(text), "%u", (unsigned)processes);
    panel_line(3, "Processes", text, KIT_TEXT);

    snprintf(text, sizeof(text), "%u", (unsigned)system.threads);
    panel_line(4, "Threads", text, KIT_TEXT);
}

static void draw(uint32_t selected)
{
    system_info_t system = {0, 0, 0};
    char text[48];

    kit_frame(KIT_VERSION, "Up/Down select   Enter open");

    for (uint32_t i = 0; i < MENU_ITEM_COUNT; ++i)
    {
        draw_item(i, i == selected);
    }

    framebuffer_fill_rect(PANEL_X, PANEL_Y - 16, PANEL_WIDTH, 352, KIT_BAR);
    kit_text(PANEL_X + 24, PANEL_Y, 200, "System", KIT_TEXT, KIT_BAR, 2);

    draw_status();

    sys_system_info(&system);
    snprintf(text, sizeof(text), "%u x %u", (unsigned)system.screen_width,
             (unsigned)system.screen_height);
    panel_line(5, "Screen", text, KIT_TEXT);

    snprintf(text, sizeof(text), "%u / %u passed", (unsigned)tests_passed, (unsigned)tests_total);
    panel_line(6, "Self-tests", text, tests_passed != tests_total ? KIT_BAD : KIT_GOOD);
}

static void open_editor(uint32_t selected)
{
    char* arguments[] = {"edit", 0};
    int code = 0;
    int error = sys_run(MENU_EDITOR, arguments, &code);

    draw(selected);

    if (error != 0 || PROCESS_FAULTED(code))
    {
        kit_text(MENU_X, 660, 900, error != 0 ? "Cannot start " MENU_EDITOR : "The editor crashed.",
                 KIT_BAD, KIT_BACKGROUND, 2);
    }
}

int main(int argc, char** argv)
{
    uint32_t selected = argc > 1 ? (uint32_t)atoi(argv[1]) % MENU_ITEM_COUNT : 0;

    tests_passed = argc > 2 ? (uint32_t)atoi(argv[2]) : 0;
    tests_total = argc > 3 ? (uint32_t)atoi(argv[3]) : 0;

    draw(selected);
    puts("Home screen ready");

    for (;;)
    {
        unsigned char key = kit_wait_key();
        uint32_t previous = selected;

        if (key == CODE_UP)
        {
            selected = (selected + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
        }
        else if (key == CODE_DOWN)
        {
            selected = (selected + 1) % MENU_ITEM_COUNT;
        }
        else if (key == CODE_ENTER && selected == MENU_EDITOR_ROW)
        {
            open_editor(selected);
        }
        else if (key == CODE_ENTER && selected == MENU_RESTART_ROW)
        {
            sys_reboot();
        }
        else if (key == CODE_ENTER)
        {
            return MENU_EXIT + (int)selected;
        }
        else if (key == 0)
        {
            kit_draw_clock();
            draw_status();
        }

        if (selected != previous)
        {
            draw_item(previous, 0);
            draw_item(selected, 1);
        }
    }
}
