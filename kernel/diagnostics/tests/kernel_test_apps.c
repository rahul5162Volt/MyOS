#include "kernel_test_apps.h"

#include "calculator/calculator_eval.h"
#include "font_render.h"
#include "framebuffer.h"

int test_font_printable_ascii(void)
{
    for (char character = '!'; character <= '~'; ++character)
    {
        if (!font_has_glyph(character))
        {
            return 0;
        }
    }

    return 1;
}

int test_font_blending(void)
{
    return framebuffer_mix(0x102030, 0xFFFFFF, 0) == 0x102030 &&
           framebuffer_mix(0x102030, 0xFFFFFF, 255) == 0xFFFFFF &&
           framebuffer_mix(0x000000, 0xFF8040, 128) == 0x804020;
}

static int calculates(const char* text, int64_t expected, int64_t left_over)
{
    int64_t result = 0;
    int64_t remainder = 0;

    return calculator_evaluate(text, &result, &remainder) == CALCULATOR_OK &&
           result == expected && remainder == left_over;
}

static int refuses(const char* text, calculator_status_t status)
{
    int64_t result = 0;
    int64_t remainder = 0;

    return calculator_evaluate(text, &result, &remainder) == status;
}

int test_calculator_eval(void)
{
    return calculates("1 + 2 * 3", 7, 0) &&
           calculates("(1+2)*3", 9, 0) &&
           calculates("10-4-3", 3, 0) &&
           calculates("-7/2", -3, -1) &&
           calculates("100000*100000", 10000000000LL, 0) &&
           refuses("1/0", CALCULATOR_DIVIDE_BY_ZERO) &&
           refuses("9223372036854775807+1", CALCULATOR_TOO_LARGE) &&
           refuses("2+", CALCULATOR_BAD_EXPRESSION) &&
           refuses("(2", CALCULATOR_BAD_EXPRESSION) &&
           refuses("((((((((((((((((((((((((((((((((((1",
                   CALCULATOR_BAD_EXPRESSION);
}
