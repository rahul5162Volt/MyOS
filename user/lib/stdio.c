#include "stdio.h"

#include <stdint.h>

#include "lib/format.h"
#include "syscall.h"

/* What printf has formatted and not yet written. */
typedef struct
{
    char text[SYSCALL_WRITE_MAX];
    uint32_t length;
    int total;
} stdio_line_t;

typedef struct
{
    char* text;
    size_t size;
    size_t length;
} stdio_buffer_t;

static void stdio_flush(stdio_line_t* line)
{
    if (line->length != 0)
    {
        sys_write(line->text, line->length);
        line->length = 0;
    }
}

static void stdio_put_line(char character, void* context)
{
    stdio_line_t* line = (stdio_line_t*)context;

    line->text[line->length++] = character;
    ++line->total;

    if (line->length == sizeof(line->text))
    {
        stdio_flush(line);
    }
}

static void stdio_put_buffer(char character, void* context)
{
    stdio_buffer_t* buffer = (stdio_buffer_t*)context;

    if (buffer->length + 1 < buffer->size)
    {
        buffer->text[buffer->length] = character;
    }

    ++buffer->length;
}

int printf(const char* format, ...)
{
    stdio_line_t line;
    va_list arguments;

    line.length = 0;
    line.total = 0;

    va_start(arguments, format);
    format_write(stdio_put_line, &line, format, arguments);
    va_end(arguments);

    stdio_flush(&line);

    return line.total;
}

int vsnprintf(char* buffer, size_t size, const char* format, va_list arguments)
{
    stdio_buffer_t output = {buffer, size, 0};

    format_write(stdio_put_buffer, &output, format, arguments);

    if (size != 0)
    {
        buffer[output.length < size ? output.length : size - 1] = '\0';
    }

    return (int)output.length;
}

int snprintf(char* buffer, size_t size, const char* format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    int length = vsnprintf(buffer, size, format, arguments);
    va_end(arguments);

    return length;
}

int putchar(int character)
{
    char text = (char)character;

    sys_write(&text, 1);

    return character;
}

int puts(const char* text)
{
    return printf("%s\n", text);
}
