#ifndef APP_WINDOW_H
#define APP_WINDOW_H

/*
 * A window a program runs in. What the program and the programs it
 * starts print and draw is queued for the window's owner (the display
 * server), and they read the keys the owner sends instead of the
 * keyboard's. See SYSCALL_WINDOW_START.
 *
 * A window is named by an id that is never reused soon; 0 is no window.
 * Closing one ends its programs at their next system call.
 */

#include <stdint.h>

#include "process/process.h"
#include "syscall/syscall_numbers.h"

/*
 * A window for `owner`, `size` being SCREEN_POINT(width, height) of what
 * its programs may draw on. Returns its id, or SYSCALL_ERROR_BUSY if all
 * are in use, or SYSCALL_ERROR_NO_MEMORY.
 */
int app_window_create(uint32_t owner, uint32_t size);

/* The first program, which app_window_read() waits for at the end. */
void app_window_attach(int id, process_t* program);

/* Gives a window back that never got a program. */
void app_window_discard(int id);

/* Whether programs in the window should go on running. */
int app_window_open(uint32_t id);

uint32_t app_window_size(uint32_t id);

/* Queues output, waiting while the queue is full. Dropped once closed. */
void app_window_print(uint32_t id, const char* text, uint32_t length);
void app_window_send(uint32_t id, const window_event_t* event);

/* The next key sent to the window; 0 if closed or `wake_tick` passed. */
uint32_t app_window_wait_key(uint32_t id, uint64_t wake_tick);

/* The owner's side. Each returns 0 or less for a window not its own. */

/* 1 with the next output, 0 if none yet, SYSCALL_WINDOW_ENDED at the end. */
int app_window_read(uint32_t owner, int id, window_event_t* event);
int app_window_key(uint32_t owner, int id, uint32_t key);
int app_window_close(uint32_t owner, int id);

/* The owner has ended: closes its windows. */
void app_window_owner_gone(uint32_t owner);

/* Frees closed windows whose program has ended. */
void app_window_sweep(void);

#endif
