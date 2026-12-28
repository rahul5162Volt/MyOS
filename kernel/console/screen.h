#ifndef SCREEN_H
#define SCREEN_H

#include <stdint.h>

/*
 * Who has drawn on the screen. A kernel screen that shows program output
 * stays off it while a program is drawing, and draws itself again after.
 */

/*
 * Program `pid` is about to draw. Returns 0 if it must not (muted, or
 * another program holds the screen).
 */
int screen_claim(uint32_t pid);

/*
 * Program `pid` takes the screen for itself until it ends. Returns 0 if
 * another program holds it.
 */
int screen_hold(uint32_t pid);

/* Program `pid` has ended. */
void screen_release(uint32_t pid);

/* Whether a program that is still running has drawn. */
int screen_taken(void);

/* Whether a program's drawing has been left behind since the last call. */
int screen_take_damage(void);

/* While muted, programs' drawing is dropped (tests run behind the splash). */
void screen_mute(int muted);

#endif
