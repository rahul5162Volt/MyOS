#ifndef SERIAL_H
#define SERIAL_H

/*
 * COM1 serial port (16550 UART).
 *
 * In QEMU, add "-serial stdio" (or "-serial file:serial.log") to see
 * the output. On real hardware, use a null-modem cable or a USB-serial
 * adapter at 115200 baud, 8N1.
 */

int serial_initialize(void);

int serial_is_available(void);

void serial_write_char(char character);
void serial_write(const char* text);

#endif
