#include "exception_format.h"

static const char digits[] =
    "0123456789ABCDEF";

void exception_format_uint32_hex(
    uint32_t value,
    char* buffer
)
{
    int i;

    buffer[0] = '0';
    buffer[1] = 'x';

    for (i = 0; i < 8; ++i)
    {
        buffer[2 + i] =
            digits[(value >> (28 - (i * 4))) & 0x0F];
    }

    buffer[10] = '\0';
}
