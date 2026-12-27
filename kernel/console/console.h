#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdint.h>

/*
 * Text output of programs. It goes to the serial port at once and into
 * a scrollback of the last CONSOLE_LINES lines, which console_draw()
 * puts on the screen.
 */

#define CONSOLE_LINES   20
#define CONSOLE_COLUMNS 96

void console_write(const char* text, uint32_t length);

/* Line `index`, 0 being the oldest one kept. "" past the newest. */
const char* console_line(uint32_t index);

void console_draw(uint16_t x, uint16_t y, uint32_t color);

#endif
