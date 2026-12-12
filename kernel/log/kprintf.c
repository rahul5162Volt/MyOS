#include "kprintf.h"

#include <stdint.h>

#include "serial.h"
#include "cpu/cpu.h"

static void kprintf_put(char character)
{
    serial_write_char(character);
}

static void kprintf_pad(int count, char pad)
{
    while (count-- > 0)
    {
        kprintf_put(pad);
    }
}

static void kprintf_string(const char* text, int width, int left_align)
{
    int length = 0;

    if (text == 0)
    {
        text = "(null)";
    }

    while (text[length] != '\0')
    {
        ++length;
    }

    if (!left_align)
    {
        kprintf_pad(width - length, ' ');
    }

    for (int i = 0; i < length; ++i)
    {
        kprintf_put(text[i]);
    }

    if (left_align)
    {
        kprintf_pad(width - length, ' ');
    }
}

/*
 * Formats an unsigned value. 64-bit values are only supported in base
 * 16, where shifting avoids libgcc's 64-bit division helpers.
 */
static void kprintf_unsigned(
    uint64_t value,
    unsigned base,
    int uppercase,
    int negative,
    int width,
    char pad,
    int left_align
)
{
    const char* digits =
        uppercase ? "0123456789ABCDEF" : "0123456789abcdef";

    char buffer[24];
    int length = 0;

    if (value == 0)
    {
        buffer[length++] = '0';
    }
    else if (base == 16)
    {
        while (value != 0)
        {
            buffer[length++] = digits[value & 0xF];
            value >>= 4;
        }
    }
    else
    {
        uint32_t value32 = (uint32_t)value;

        while (value32 != 0)
        {
            buffer[length++] = digits[value32 % base];
            value32 /= base;
        }
    }

    int total = length + (negative ? 1 : 0);

    if (negative && pad == '0')
    {
        kprintf_put('-');
    }

    if (!left_align)
    {
        kprintf_pad(width - total, pad);
    }

    if (negative && pad != '0')
    {
        kprintf_put('-');
    }

    while (length > 0)
    {
        kprintf_put(buffer[--length]);
    }

    if (left_align)
    {
        kprintf_pad(width - total, ' ');
    }
}

void kvprintf(const char* format, va_list arguments)
{
    while (*format)
    {
        if (*format != '%')
        {
            kprintf_put(*format++);
            continue;
        }

        ++format;

        int left_align = 0;
        char pad = ' ';
        int width = 0;
        int long_long = 0;

        if (*format == '-')
        {
            left_align = 1;
            ++format;
        }

        if (*format == '0')
        {
            pad = '0';
            ++format;
        }

        while (*format >= '0' && *format <= '9')
        {
            width = width * 10 + (*format - '0');
            ++format;
        }

        if (format[0] == 'l' && format[1] == 'l')
        {
            long_long = 1;
            format += 2;
        }
        else if (*format == 'l')
        {
            ++format;
        }

        switch (*format)
        {
            case 'c':
                kprintf_put((char)va_arg(arguments, int));
                break;

            case 's':
                kprintf_string(
                    va_arg(arguments, const char*),
                    width,
                    left_align
                );
                break;

            case 'd':
            case 'i':
            {
                int32_t value = (int32_t)va_arg(arguments, int);
                uint32_t magnitude =
                    value < 0 ? (uint32_t)0 - (uint32_t)value
                              : (uint32_t)value;

                kprintf_unsigned(
                    magnitude, 10, 0, value < 0,
                    width, pad, left_align
                );
                break;
            }

            case 'u':
                kprintf_unsigned(
                    (uint32_t)va_arg(arguments, unsigned int), 10, 0, 0,
                    width, pad, left_align
                );
                break;

            case 'x':
            case 'X':
            {
                uint64_t value =
                    long_long ? va_arg(arguments, uint64_t)
                              : (uint32_t)va_arg(arguments, unsigned int);

                kprintf_unsigned(
                    value, 16, *format == 'X', 0,
                    width, pad, left_align
                );
                break;
            }

            case 'p':
                kprintf_put('0');
                kprintf_put('x');
                kprintf_unsigned(
                    (uintptr_t)va_arg(arguments, void*), 16, 0, 0,
                    8, '0', 0
                );
                break;

            case '%':
                kprintf_put('%');
                break;

            case '\0':
                return;

            default:
                /* Unknown conversion: print it verbatim. */
                kprintf_put('%');
                kprintf_put(*format);
                break;
        }

        ++format;
    }
}

void kprintf(const char* format, ...)
{
    va_list arguments;

    /* Keep each message in one piece when threads print at once. */
    uint32_t flags = cpu_irq_save();

    va_start(arguments, format);
    kvprintf(format, arguments);
    va_end(arguments);

    cpu_irq_restore(flags);
}
