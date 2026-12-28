#ifndef USB_HID_H
#define USB_HID_H

#include <stdint.h>

/*
 * Boot-protocol reports of USB keyboards and mice, turned into the same
 * key and mouse events the PS/2 drivers make.
 */

#define USB_HID_KEYBOARD_REPORT 8
#define USB_HID_KEYS            6

/* What one keyboard is holding down; zero is nothing. */
typedef struct
{
    uint8_t modifiers;
    uint8_t keys[USB_HID_KEYS];
    uint8_t repeat_usage; /* the key that repeats, or 0 */
    uint64_t repeat_tick; /* when it next does */
} usb_keyboard_t;

/*
 * A report says which keys are down; the changes since the last one
 * become presses and releases. `now` is in timer ticks.
 */
void usb_keyboard_report(usb_keyboard_t* keyboard, const uint8_t* report, uint32_t length,
                         uint64_t now);

/* USB keyboards don't repeat a held key themselves: call every tick. */
void usb_keyboard_repeat(usb_keyboard_t* keyboard, uint64_t now);

/* Lets go of everything, for a keyboard that was unplugged. */
void usb_keyboard_release(usb_keyboard_t* keyboard);

void usb_mouse_report(const uint8_t* report, uint32_t length);

#endif
