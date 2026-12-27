#include "screen_kit.h"

#include "font.h"
#include "framebuffer.h"
#include "keyboard.h"
#include "rtc.h"
#include "time/timer.h"

void kit_line_clear(kit_line_t* line)
{
    line->length = 0;
    line->text[0] = '\0';
}

void kit_line_text(kit_line_t* line, const char* text)
{
    while (*text != '\0' && line->length < sizeof(line->text) - 1)
    {
        line->text[line->length++] = *text++;
    }

    line->text[line->length] = '\0';
}

void kit_line_number(kit_line_t* line, int64_t value)
{
    char digits[24];
    uint32_t position = sizeof(digits) - 1;
    uint64_t rest = value < 0 ? 0 - (uint64_t)value : (uint64_t)value;

    digits[position] = '\0';

    do
    {
        digits[--position] = (char)('0' + rest % 10);
        rest /= 10;
    } while (rest != 0);

    if (value < 0)
    {
        digits[--position] = '-';
    }

    kit_line_text(line, &digits[position]);
}

void kit_line_pad(kit_line_t* line, uint32_t column)
{
    while (line->length < column && line->length < sizeof(line->text) - 1)
    {
        line->text[line->length++] = ' ';
    }

    line->text[line->length] = '\0';
}

void kit_text(uint16_t x, uint16_t y, uint16_t width, const char* text, uint32_t color,
              uint32_t background, uint8_t scale)
{
    framebuffer_fill_rect(x, y, width, (uint16_t)(16 * scale), background);
    font_draw_string_scaled(x, y, text, color, scale);
}

static void kit_line_two_digits(kit_line_t* line, uint32_t value)
{
    if (value < 10)
    {
        kit_line_text(line, "0");
    }

    kit_line_number(line, value);
}

/* "Dec 27, 2026 22:48:05", left of the uptime. Blank if unreadable. */
static void kit_draw_time(void)
{
    static const char* const months[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                           "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    rtc_time_t now;
    kit_line_t line;

    kit_line_clear(&line);

    if (rtc_read(&now))
    {
        kit_line_text(&line, months[now.month - 1]);
        kit_line_text(&line, " ");
        kit_line_number(&line, now.day);
        kit_line_text(&line, ", ");
        kit_line_number(&line, now.year);
        kit_line_text(&line, " ");
        kit_line_two_digits(&line, now.hour);
        kit_line_text(&line, ":");
        kit_line_two_digits(&line, now.minute);
        kit_line_text(&line, ":");
        kit_line_two_digits(&line, now.second);
    }

    kit_text(KIT_SCREEN_WIDTH - 700, 8, 420, line.text, KIT_TEXT, KIT_BAR, 2);
}

void kit_draw_clock(void)
{
    uint32_t seconds = (uint32_t)(timer_uptime_ms() / 1000);
    uint32_t minutes = seconds / 60;
    kit_line_t line;

    kit_line_clear(&line);
    kit_line_text(&line, "up ");
    kit_line_number(&line, minutes / 60);
    kit_line_text(&line, ":");
    kit_line_two_digits(&line, minutes % 60);
    kit_line_text(&line, ":");
    kit_line_two_digits(&line, seconds % 60);

    kit_text(KIT_SCREEN_WIDTH - 224, 8, 208, line.text, KIT_DIM, KIT_BAR, 2);

    kit_draw_time();
}

void kit_frame(const char* title, const char* keys)
{
    framebuffer_clear(KIT_BACKGROUND);

    framebuffer_fill_rect(0, 0, KIT_SCREEN_WIDTH, KIT_BAR_HEIGHT, KIT_BAR);
    font_draw_string_scaled(24, 8, title, KIT_TEXT, 2);
    kit_draw_clock();

    framebuffer_fill_rect(0, KIT_SCREEN_HEIGHT - KIT_BAR_HEIGHT, KIT_SCREEN_WIDTH, KIT_BAR_HEIGHT,
                          KIT_BAR);
    font_draw_string_scaled(24, KIT_SCREEN_HEIGHT - 40, keys, KIT_DIM, 2);
}

unsigned char kit_wait_key(void)
{
    /* The first tick of the next second, when the clock changes. */
    uint64_t next_second = (timer_uptime_ms() / 1000 + 1) * (uint64_t)TIMER_HZ;

    key_event_t event;

    while (keyboard_read_event_until(&event, next_second))
    {
        if (event.code != 0 && !(event.flags & KEY_RELEASED))
        {
            return event.code;
        }
    }

    return 0;
}
