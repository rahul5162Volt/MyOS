/*
 * What os/screen_kit.c needs from the kernel, done with system calls, so
 * that programs' screens look like the kernel's own.
 */

#include <stdint.h>

#include "font.h"
#include "framebuffer.h"
#include "keyboard.h"
#include "rtc.h"
#include "syscall.h"
#include "time/timer.h"

void framebuffer_fill_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint32_t color)
{
    sys_draw_rect(SCREEN_POINT(x, y), SCREEN_POINT(width, height), color);
}

void framebuffer_clear(uint32_t color)
{
    framebuffer_fill_rect(0, 0, 0xFFFF, 0xFFFF, color);
}

void font_draw_string_scaled(uint16_t x, uint16_t y, const char* text, uint32_t color,
                             uint8_t scale)
{
    sys_draw_text(SCREEN_POINT(x, y), text, color, scale);
}

/* Wraps after 49 days, as sys_uptime does. */
uint64_t timer_uptime_ms(void)
{
    return sys_uptime();
}

/* The date of the day `days` after Jan 1, 1970 (Howard Hinnant's method). */
static void date_from_days(uint32_t days, rtc_time_t* time)
{
    uint32_t z = days + 719468;
    uint32_t era = z / 146097;
    uint32_t day_of_era = z - era * 146097;
    uint32_t year_of_era =
        (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    uint32_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    uint32_t month_index = (5 * day_of_year + 2) / 153; /* 0 is March */
    uint32_t month = month_index < 10 ? month_index + 3 : month_index - 9;

    time->day = (uint8_t)(day_of_year - (153 * month_index + 2) / 5 + 1);
    time->month = (uint8_t)month;
    time->year = (uint16_t)(year_of_era + era * 400 + (month <= 2));
}

int rtc_read(rtc_time_t* time)
{
    uint32_t seconds = sys_time();

    if (seconds == 0)
    {
        return 0;
    }

    date_from_days(seconds / 86400, time);
    time->hour = (uint8_t)(seconds / 3600 % 24);
    time->minute = (uint8_t)(seconds / 60 % 60);
    time->second = (uint8_t)(seconds % 60);

    return 1;
}

int keyboard_read_event_until(key_event_t* event, uint64_t wake_tick)
{
    uint64_t wake = wake_tick * 1000 / TIMER_HZ;
    uint64_t now = timer_uptime_ms();
    uint32_t packed = sys_wait_key(wake > now ? (uint32_t)(wake - now) : 0);

    event->code = (uint8_t)KEY_EVENT_CODE(packed);
    event->flags = (uint8_t)KEY_EVENT_FLAGS(packed);
    event->ascii = (char)KEY_EVENT_ASCII(packed);

    return packed != 0;
}
