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

/* Everything inside the clip: background, bars, windows and pointer. */
void paint_desktop(canvas_t* canvas, const desktop_t* desktop, int pointer_x, int pointer_y);

#endif
