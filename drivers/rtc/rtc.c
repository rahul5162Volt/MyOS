#include "rtc.h"

#include "cpu/cpu.h"
#include "io.h"

#define CMOS_INDEX 0x70
#define CMOS_DATA  0x71

#define RTC_SECOND   0x00
#define RTC_MINUTE   0x02
#define RTC_HOUR     0x04
#define RTC_DAY      0x07
#define RTC_MONTH    0x08
#define RTC_YEAR     0x09
#define RTC_STATUS_A 0x0A
#define RTC_STATUS_B 0x0B

#define RTC_UPDATING 0x80 /* status A: registers are changing */
#define RTC_24_HOUR  0x02 /* status B */
#define RTC_BINARY   0x04 /* status B: clear means BCD */
#define RTC_PM       0x80 /* hour register in 12-hour mode */

/* An update takes about 2 ms; give up on a chip that never finishes. */
#define RTC_WAIT_LIMIT 100000
#define RTC_ATTEMPTS   4

static uint8_t rtc_register(uint8_t index)
{
    /* Nobody may move the index between the two port accesses. */
    uint32_t flags = cpu_irq_save();

    outb(CMOS_INDEX, index);
    uint8_t value = inb(CMOS_DATA);

    cpu_irq_restore(flags);

    return value;
}

static int rtc_read_raw(rtc_raw_t* raw)
{
    for (uint32_t i = 0; rtc_register(RTC_STATUS_A) & RTC_UPDATING; ++i)
    {
        if (i == RTC_WAIT_LIMIT)
        {
            return 0;
        }
    }

    raw->second = rtc_register(RTC_SECOND);
    raw->minute = rtc_register(RTC_MINUTE);
    raw->hour = rtc_register(RTC_HOUR);
    raw->day = rtc_register(RTC_DAY);
    raw->month = rtc_register(RTC_MONTH);
    raw->year = rtc_register(RTC_YEAR);
    raw->status_b = rtc_register(RTC_STATUS_B);

    return 1;
}

static uint8_t rtc_number(uint8_t value, uint8_t status_b)
{
    if (status_b & RTC_BINARY)
    {
        return value;
    }

    return (uint8_t)((value >> 4) * 10 + (value & 0x0F));
}

static int rtc_is_leap(uint32_t year)
{
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

static uint32_t rtc_month_days(uint32_t year, uint32_t month)
{
    static const uint8_t days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    return days[month - 1] + (month == 2 && rtc_is_leap(year) ? 1u : 0u);
}

int rtc_decode(const rtc_raw_t* raw, rtc_time_t* time)
{
    uint8_t hour = raw->hour;
    int pm = 0;

    if (!(raw->status_b & RTC_24_HOUR))
    {
        pm = (hour & RTC_PM) != 0;
        hour &= (uint8_t)~RTC_PM;
    }

    hour = rtc_number(hour, raw->status_b);

    if (!(raw->status_b & RTC_24_HOUR))
    {
        if (hour < 1 || hour > 12)
        {
            return 0;
        }

        /* 12 AM is midnight and 12 PM is noon. */
        hour = (uint8_t)(hour % 12 + (pm ? 12 : 0));
    }

    time->year = (uint16_t)(2000 + rtc_number(raw->year, raw->status_b));
    time->month = rtc_number(raw->month, raw->status_b);
    time->day = rtc_number(raw->day, raw->status_b);
    time->hour = hour;
    time->minute = rtc_number(raw->minute, raw->status_b);
    time->second = rtc_number(raw->second, raw->status_b);

    return time->month >= 1 && time->month <= 12 && time->day >= 1 &&
           time->day <= rtc_month_days(time->year, time->month) && time->hour < 24 &&
           time->minute < 60 && time->second < 60;
}

static int rtc_same(const rtc_raw_t* a, const rtc_raw_t* b)
{
    return a->second == b->second && a->minute == b->minute && a->hour == b->hour &&
           a->day == b->day && a->month == b->month && a->year == b->year;
}

int rtc_read(rtc_time_t* time)
{
    rtc_raw_t first;
    rtc_raw_t second;

    /* An update can start in the middle of a read: two must agree. */
    for (uint32_t i = 0; i < RTC_ATTEMPTS; ++i)
    {
        if (rtc_read_raw(&first) && rtc_read_raw(&second) && rtc_same(&first, &second))
        {
            return rtc_decode(&first, time);
        }
    }

    return 0;
}

uint32_t rtc_unix_seconds(const rtc_time_t* time)
{
    uint32_t days = 0;

    for (uint32_t year = 1970; year < time->year; ++year)
    {
        days += rtc_is_leap(year) ? 366 : 365;
    }

    for (uint32_t month = 1; month < time->month; ++month)
    {
        days += rtc_month_days(time->year, month);
    }

    days += time->day - 1u;

    return ((days * 24 + time->hour) * 60 + time->minute) * 60 + time->second;
}
