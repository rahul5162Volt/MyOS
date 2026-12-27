#include "kernel_test_clock.h"

#include <stdint.h>

#include "rtc.h"
#include "time/timer.h"

static int test_decodes(rtc_raw_t raw, uint32_t seconds)
{
    rtc_time_t time;

    return rtc_decode(&raw, &time) && rtc_unix_seconds(&time) == seconds;
}

static int test_rejects(rtc_raw_t raw)
{
    rtc_time_t time;

    return !rtc_decode(&raw, &time);
}

int test_clock_decode(void)
{
    /* Registers: second, minute, hour, day, month, year, status B. */
    return test_decodes((rtc_raw_t){0x05, 0x48, 0x22, 0x27, 0x12, 0x26, 0x02}, 1798411685) &&
           test_decodes((rtc_raw_t){56, 34, 12, 29, 2, 24, 0x06}, 1709210096) &&
           /* 12-hour: 12:34:56 PM, then midnight as 12 AM. */
           test_decodes((rtc_raw_t){0x56, 0x34, 0x92, 0x29, 0x02, 0x24, 0x00}, 1709210096) &&
           test_decodes((rtc_raw_t){0x00, 0x00, 0x12, 0x01, 0x03, 0x00, 0x00}, 951868800) &&
           test_rejects((rtc_raw_t){0, 0, 0, 29, 2, 26, 0x06}) &&
           test_rejects((rtc_raw_t){0, 0, 24, 1, 1, 26, 0x06}) &&
           test_rejects((rtc_raw_t){0, 0, 0, 1, 13, 26, 0x06});
}

int test_clock_ticks(void)
{
    rtc_time_t before;
    rtc_time_t after;

    if (!rtc_read(&before))
    {
        return 0;
    }

    timer_sleep_ms(1100);

    if (!rtc_read(&after))
    {
        return 0;
    }

    uint32_t passed = rtc_unix_seconds(&after) - rtc_unix_seconds(&before);

    return passed >= 1 && passed <= 3;
}
