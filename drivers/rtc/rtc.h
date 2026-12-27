#ifndef RTC_H
#define RTC_H

#include <stdint.h>

/*
 * The battery-backed clock in the CMOS chip. It has no time zone: it
 * holds whatever it was set to, local time on a Windows PC.
 */

typedef struct
{
    uint16_t year;
    uint8_t month; /* 1-12 */
    uint8_t day;   /* 1-31 */
    uint8_t hour;  /* 0-23 */
    uint8_t minute;
    uint8_t second;
} rtc_time_t;

/* The clock's registers as read, before decoding. */
typedef struct
{
    uint8_t second;
    uint8_t minute;
    uint8_t hour;
    uint8_t day;
    uint8_t month;
    uint8_t year; /* two digits, taken as 20xx */
    uint8_t status_b;
} rtc_raw_t;

/* The current date and time. Returns 0 if the clock can't be read. */
int rtc_read(rtc_time_t* time);

/* Handles BCD and 12-hour registers. Returns 0 for an impossible date or time. */
int rtc_decode(const rtc_raw_t* raw, rtc_time_t* time);

/* Seconds since 1970-01-01 00:00:00, ignoring time zones. */
uint32_t rtc_unix_seconds(const rtc_time_t* time);

#endif
