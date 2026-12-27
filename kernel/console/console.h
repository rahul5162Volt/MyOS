#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdint.h>

/*
 * Text output of programs. It goes to the serial port at once and into
 * a scrollback of the last CONSOLE_LINES lines, which console_draw()
 * puts on the screen. Safe to call from any thread.
 *
 * A line has one writer: if another writer (or the kernel log) prints
 * while a line is unfinished, that line ends there and a new one starts.
 */

#define CONSOLE_LINES   20
#define CONSOLE_COLUMNS 96

/* `writer` is the pid of the program printing; kernel threads pick their own id. */
void console_write(uint32_t writer, const char* text, uint32_t length);

/* Ends an unfinished line, so what follows starts on its own. */
void console_end_line(void);

void console_clear(void);

/* Line `index`, 0 being the oldest one kept. "" past the newest. */
const char* console_line(uint32_t index);

void console_draw(uint16_t x, uint16_t y, uint32_t color);

#endif
