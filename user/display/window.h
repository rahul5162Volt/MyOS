#ifndef DISPLAY_WINDOW_H
#define DISPLAY_WINDOW_H

#include <stdint.h>

/*
 * The window manager's state: where the windows are, which is on top
 * and what the mouse is dragging. Nothing here draws.
 */

#define WINDOW_MAX          8
#define WINDOW_LINES        4
#define WINDOW_TITLE_HEIGHT 28
/* How much of a window stays on the screen when dragged off a side. */
#define WINDOW_GRIP 64
/* The square at the right of a program's title bar that closes it. */
#define WINDOW_CLOSE_WIDTH 28

typedef struct
{
    int x;
    int y;
    int width;
    int height;
} rect_t;

typedef struct
{
    rect_t frame; /* the title bar included */
    const char* title;
    const char* lines[WINDOW_LINES]; /* 0 past the last one */
    int app;                         /* 1 + the program inside, 0 for none */
} window_t;

typedef struct
{
    window_t windows[WINDOW_MAX]; /* back to front: the last has the focus */
    int count;
    rect_t area; /* where title bars may go */
    int dragging;
    int grab_x; /* from the window's corner to the pointer */
    int grab_y;
    uint32_t buttons; /* as of the last event */
    int close_app;    /* the app of a close box just pressed, else 0 */
} desktop_t;

int rect_empty(rect_t rect);

int rect_contains(rect_t rect, int x, int y);

/* The smallest rectangle around both; an empty one adds nothing. */
rect_t rect_union(rect_t a, rect_t b);

rect_t rect_intersect(rect_t a, rect_t b);

void desktop_init(desktop_t* desktop, rect_t area);

/* Puts a window on top. Returns 0 if there is no room for more. */
int desktop_add(desktop_t* desktop, window_t window);

/* The topmost window at a point, or -1. */
int desktop_window_at(const desktop_t* desktop, int x, int y);

/* Takes the window of app `app` away. Returns where it was. */
rect_t desktop_remove(desktop_t* desktop, int app);

/* The app of the front window, or 0. */
int desktop_focused_app(const desktop_t* desktop);

/*
 * The mouse is at (x, y) with `buttons` held. A left press brings the
 * window under it to the front; on its title bar it starts a drag.
 * Returns the part of the screen that now looks different.
 */
rect_t desktop_mouse(desktop_t* desktop, int x, int y, uint32_t buttons);

#endif
