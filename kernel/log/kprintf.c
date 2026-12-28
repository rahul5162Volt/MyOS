#include "kprintf.h"

#include "console/console.h"
#include "cpu/cpu.h"
#include "lib/format.h"
#include "serial.h"

static void kprintf_put(char character, void* context)
{
    (void)context;
    serial_write_char(character);
}

void kvprintf(const char* format, va_list arguments)
{
    format_write(kprintf_put, 0, format, arguments);
}

void kprintf(const char* format, ...)
{
    va_list arguments;

    /* Keep each message in one piece when threads print at once. */
    uint32_t flags = cpu_irq_save();

    /* A program's unfinished line must not run into the log. */
    console_end_line();

    va_start(arguments, format);
    kvprintf(format, arguments);
    va_end(arguments);

    cpu_irq_restore(flags);
}
