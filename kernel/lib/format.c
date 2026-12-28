#include "format.h"

#include <stdint.h>

typedef struct
{
    format_put_t put;
    void* context;
} format_output_t;

static void format_put(const format_output_t* output, char character)
{
    output->put(character, output->context);
}

static void format_pad(const format_output_t* output, int count, char pad)
{
    while (count-- > 0)
    {
        format_put(output, pad);
    }
}

static void format_string(const format_output_t* output, const char* text, int width,
                          int left_align)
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
        format_pad(output, width - length, ' ');
    }

    for (int i = 0; i < length; ++i)
    {
        format_put(output, text[i]);
    }

    if (left_align)
    {
        format_pad(output, width - length, ' ');
    }
}

/*
 * Formats an unsigned value. 64-bit values are only supported in base
 * 16, where shifting avoids libgcc's 64-bit division helpers.
 */
static void format_unsigned(const format_output_t* output, uint64_t value, unsigned base,
                            int uppercase, int negative, int width, char pad, int left_align)
{
    const char* digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";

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
        format_put(output, '-');
    }

    if (!left_align)
    {
        format_pad(output, width - total, pad);
    }

    if (negative && pad != '0')
    {
        format_put(output, '-');
    }

    while (length > 0)
    {
        format_put(output, buffer[--length]);
    }

    if (left_align)
    {
        format_pad(output, width - total, ' ');
    }
}

void format_write(format_put_t put, void* context, const char* format, va_list arguments)
{
    format_output_t output = {put, context};

    while (*format)
    {
        if (*format != '%')
        {
            format_put(&output, *format++);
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
                format_put(&output, (char)va_arg(arguments, int));
                break;

            case 's':
                format_string(&output, va_arg(arguments, const char*), width, left_align);
                break;

            case 'd':
            case 'i':
            {
                int32_t value = (int32_t)va_arg(arguments, int);
                uint32_t magnitude = value < 0 ? (uint32_t)0 - (uint32_t)value : (uint32_t)value;

                format_unsigned(&output, magnitude, 10, 0, value < 0, width, pad, left_align);
                break;
            }

            case 'u':
                format_unsigned(&output, (uint32_t)va_arg(arguments, unsigned int), 10, 0, 0, width,
                                pad, left_align);
                break;

            case 'x':
            case 'X':
            {
                uint64_t value = long_long ? va_arg(arguments, uint64_t)
                                           : (uint32_t)va_arg(arguments, unsigned int);

                format_unsigned(&output, value, 16, *format == 'X', 0, width, pad, left_align);
                break;
            }

            case 'p':
                format_put(&output, '0');
                format_put(&output, 'x');
                format_unsigned(&output, (uintptr_t)va_arg(arguments, void*), 16, 0, 0, 8, '0', 0);
                break;

            case '%':
                format_put(&output, '%');
                break;

            case '\0':
                return;

            default:
                /* Unknown conversion: print it verbatim. */
                format_put(&output, '%');
                format_put(&output, *format);
                break;
        }

        ++format;
    }
}
