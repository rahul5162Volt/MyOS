#include "console.h"

#include "cpu/cpu.h"
#include "font.h"
#include "serial.h"
#include "string.h"

static char console_lines[CONSOLE_LINES][CONSOLE_COLUMNS + 1];
static uint32_t console_row;
static uint32_t console_column;
static int console_line_pending;    /* a newline not yet scrolled for */

static void console_new_line(void)
{
    if (console_row < CONSOLE_LINES - 1)
    {
        ++console_row;
    }
    else
    {
        memmove(console_lines[0], console_lines[1],
                sizeof(console_lines) - sizeof(console_lines[0]));
    }

    memset(console_lines[console_row], 0, sizeof(console_lines[0]));
    console_column = 0;
}

void console_write(const char* text, uint32_t length)
{
    uint32_t flags = cpu_irq_save();

    for (uint32_t i = 0; i < length; ++i)
    {
        char character = text[i];

        serial_write_char(character);

        if (console_line_pending || console_column == CONSOLE_COLUMNS)
        {
            console_new_line();
            console_line_pending = 0;
        }

        if (character == '\n')
        {
            console_line_pending = 1;
        }
        else
        {
            console_lines[console_row][console_column++] =
                (character >= ' ' && character <= '~') ? character : '?';
        }
    }

    cpu_irq_restore(flags);
}

const char* console_line(uint32_t index)
{
    return index < CONSOLE_LINES ? console_lines[index] : "";
}

void console_draw(uint16_t x, uint16_t y, uint32_t color)
{
    for (uint32_t i = 0; i < CONSOLE_LINES; ++i)
    {
        font_draw_string(x, (uint16_t)(y + i * FONT_CELL_HEIGHT),
                         console_lines[i], color);
    }
}
