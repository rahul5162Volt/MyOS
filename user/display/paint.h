#ifndef DISPLAY_PAINT_H
#define DISPLAY_PAINT_H

#include <stdint.h>

#include "window.h"

/*
 * Draws the desktop into a picture in memory, which is then copied to
 * the screen, so nothing is seen half drawn.
 */

typedef struct
{
    uint32_t* pixels; /* width * height of them */
    int width;
    int height;
    rect_t clip; /* nothing outside it changes */
} canvas_t;

#define PAINT_POINTER_WIDTH  12
#define PAINT_POINTER_HEIGHT 19

/* The buttons of the top bar. */
#define PAINT_BUTTON_SHELL  1
#define PAINT_BUTTON_EDITOR 2
#define PAINT_BUTTON_EXIT   3

/* The top bar button at a point, or 0. */
int paint_button_at(int width, int x, int y);

void paint_fill(canvas_t* canvas, rect_t rect, uint32_t color);

/* Text in the screen font, cut to the clip; scale 1 or 2. */
void paint_string(canvas_t* canvas, int x, int y, const char* text, uint32_t color, int scale);

struct app;

/*
 * Everything inside the clip: background, bars, windows and pointer.
 * `apps` is the programs windows refer to; 0 if none does.
 */
void paint_desktop(canvas_t* canvas, const desktop_t* desktop, const struct app* apps,
                   int pointer_x, int pointer_y);

#endif
