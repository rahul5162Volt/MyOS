#ifndef DISPLAY_APPS_H
#define DISPLAY_APPS_H

#include <stdint.h>

#include "paint.h"
#include "syscall/syscall_numbers.h"

/*
 * What the programs running in windows show. Each has either its
 * printed text or, once it draws, a picture of its own; printing again
 * goes back to the text.
 */

#define APPS_MAX     4
#define APPS_WIDTH   736 /* of a window's inside */
#define APPS_HEIGHT  480
#define APPS_COLUMNS 72
#define APPS_ROWS    29

typedef struct app
{
    int used;
    int id;           /* the kernel's window */
    uint32_t* pixels; /* the picture, APPS_WIDTH * APPS_HEIGHT; kept */
    int drawing;      /* whether the picture is what shows */
    char cells[APPS_ROWS][APPS_COLUMNS + 1];
    int row;
    int column;
} app_t;

/* Empties the text and shows it. */
void apps_clear(app_t* app);

/* Applies one piece of a program's output. */
void apps_apply(app_t* app, const window_event_t* event);

/* Draws the inside of a window with its corner at (x, y), within the clip. */
void apps_paint(canvas_t* canvas, const app_t* app, int x, int y);

#endif
