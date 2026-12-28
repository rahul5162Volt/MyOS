#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>

/*
 * The mouse driver turns 3-byte PS/2 packets into events with a
 * position on the screen. Readers sleep until one arrives.
 */

#define MOUSE_BUTTON_LEFT   0x01
#define MOUSE_BUTTON_RIGHT  0x02
#define MOUSE_BUTTON_MIDDLE 0x04

typedef struct
{
    int16_t x; /* position, kept inside the bounds */
    int16_t y;
    int16_t dx; /* movement in this packet; y grows downwards */
    int16_t dy;
    uint8_t buttons; /* MOUSE_BUTTON_* held down */
} mouse_event_t;

/* Packet bytes collected so far; zero is the start. */
typedef struct
{
    uint8_t bytes[3];
    uint8_t count;
} mouse_decoder_t;

/*
 * Takes one byte. Returns 1 and fills dx, dy and buttons of `event`
 * when it completes a packet.
 */
int mouse_decode(mouse_decoder_t* decoder, uint8_t byte, mouse_event_t* event);

/* Adds the mouse to the input devices. */
void mouse_register(void);
void mouse_register_usb(void);

/* The area the position stays in; it moves to the middle, nothing held. */
void mouse_set_bounds(uint16_t width, uint16_t height);

void mouse_get_bounds(uint16_t* width, uint16_t* height);

/* Where the mouse is and what is held, without taking an event. */
void mouse_get_state(mouse_event_t* state);

/* Sleeps until there is an event. */
void mouse_read_event(mouse_event_t* event);

/* Same, but gives up at timer tick `wake_tick` and returns 0. */
int mouse_read_event_until(mouse_event_t* event, uint64_t wake_tick);

/* Throws away queued events. */
void mouse_flush(void);

/*
 * A movement and the buttons held down, from any mouse; y grows
 * downwards.
 */
void mouse_move(int dx, int dy, uint8_t buttons);

/* One byte from the mouse, as the interrupt gets it (tests use it). */
void mouse_handle_byte(uint8_t byte);

#endif
