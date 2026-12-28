#ifndef DISPLAY_SELFTEST_H
#define DISPLAY_SELFTEST_H

/*
 * Checks the window manager and its drawing on a small picture in
 * memory. Returns 0, or the number of the first check that failed.
 */
int selftest_windows(void);

/*
 * Programs in windows: no screen needed. Returns 0, or the number of the
 * first check that failed.
 */
int selftest_apps(void);

#endif
