#include "serial.h"

#include "io.h"

#define COM1 0x3F8

#define SERIAL_DATA          (COM1 + 0)
#define SERIAL_INTERRUPT     (COM1 + 1)
#define SERIAL_DIVISOR_LOW   (COM1 + 0)
#define SERIAL_DIVISOR_HIGH  (COM1 + 1)
#define SERIAL_FIFO_CONTROL  (COM1 + 2)
#define SERIAL_LINE_CONTROL  (COM1 + 3)
#define SERIAL_MODEM_CONTROL (COM1 + 4)
#define SERIAL_LINE_STATUS   (COM1 + 5)

#define SERIAL_LINE_STATUS_TRANSMIT_EMPTY 0x20

/* Give up on a stuck UART instead of hanging the kernel. */
#define SERIAL_TRANSMIT_SPIN_LIMIT 100000

static int serial_available;

int serial_initialize(void)
{
    outb(SERIAL_INTERRUPT, 0x00);       /* No UART interrupts; we poll. */
    outb(SERIAL_LINE_CONTROL, 0x80);    /* DLAB on to set the divisor.  */
    outb(SERIAL_DIVISOR_LOW, 0x01);     /* 115200 / 1 = 115200 baud.    */
    outb(SERIAL_DIVISOR_HIGH, 0x00);
    outb(SERIAL_LINE_CONTROL, 0x03);    /* 8 bits, no parity, 1 stop.   */
    outb(SERIAL_FIFO_CONTROL, 0xC7);    /* FIFO on, cleared, 14 bytes.  */

    /*
     * Loopback self-test: if the byte doesn't come back, there is no
     * UART here and serial output is silently disabled.
     */
    outb(SERIAL_MODEM_CONTROL, 0x1E);
    outb(SERIAL_DATA, 0xAE);

    if (inb(SERIAL_DATA) != 0xAE)
    {
        serial_available = 0;
        return 0;
    }

    outb(SERIAL_MODEM_CONTROL, 0x0F);   /* Normal operation. */

    serial_available = 1;
    return 1;
}

int serial_is_available(void)
{
    return serial_available;
}

void serial_write_char(char character)
{
    if (!serial_available)
    {
        return;
    }

    if (character == '\n')
    {
        serial_write_char('\r');
    }

    for (int spin = 0; spin < SERIAL_TRANSMIT_SPIN_LIMIT; ++spin)
    {
        if (inb(SERIAL_LINE_STATUS) & SERIAL_LINE_STATUS_TRANSMIT_EMPTY)
        {
            outb(SERIAL_DATA, (unsigned char)character);
            return;
        }
    }
}

void serial_write(const char* text)
{
    while (*text)
    {
        serial_write_char(*text++);
    }
}
