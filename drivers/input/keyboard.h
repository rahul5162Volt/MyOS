#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>

#include "syscall/syscall_numbers.h" /* KEY_* flags */

/*
 * The keyboard interrupt turns scancodes into key events and queues
 * them. Readers sleep until one arrives. There is one queue for the
 * whole system: each event goes to one reader.
 */

typedef struct
{
    uint8_t code;  /* set 1 scancode without the release bit */
    uint8_t flags; /* KEY_*: modifiers as they were at this key */
    char ascii;    /* 0 if the key has no character */
} key_event_t;

/* Sleeps until there is an event. */
void keyboard_read_event(key_event_t* event);

/* Same, but gives up at timer tick `wake_tick` and returns 0. */
int keyboard_read_event_until(key_event_t* event, uint64_t wake_tick);

/* Whether events are waiting to be read. */
int keyboard_pending(void);

/* Throws away queued events. */
void keyboard_flush(void);

/*
 * The rest describes keys for the kernel's screens. The modifiers (and
 * so the character) are those of the last event read.
 */
char keyboard_scancode_to_ascii(unsigned char scancode);

int keyboard_is_enter(unsigned char scancode);
int keyboard_is_backspace(unsigned char scancode);
int keyboard_is_delete(unsigned char scancode);
int keyboard_is_tab(unsigned char scancode);

int keyboard_is_shift_pressed(void);
int keyboard_is_ctrl_pressed(void);

int keyboard_is_arrow_left(unsigned char scancode);
int keyboard_is_arrow_right(unsigned char scancode);
int keyboard_is_arrow_up(unsigned char scancode);
int keyboard_is_arrow_down(unsigned char scancode);

int keyboard_is_home(unsigned char scancode);
int keyboard_is_end(unsigned char scancode);

/* Adds the keyboard to the input devices. */
void keyboard_register(void);
void keyboard_register_usb(void);

/*
 * One key pressed or released: its set 1 code and whether it has the
 * extended prefix. Keyboards that don't send scancodes (USB) use this.
 */
void keyboard_handle_key(uint8_t code, int extended, int released);

/* One byte from the keyboard, as the interrupt gets it (tests use it). */
void keyboard_handle_scancode(uint8_t byte);

#endif
