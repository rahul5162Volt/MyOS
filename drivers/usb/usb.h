#ifndef USB_H
#define USB_H

#include <stdint.h>

/*
 * What USB devices say about themselves. Only the parts needed to find
 * boot-protocol keyboards and mice.
 */

#define USB_HID_KEYBOARD 1 /* boot interface protocols */
#define USB_HID_MOUSE    2

typedef struct
{
    uint8_t protocol;  /* USB_HID_KEYBOARD or USB_HID_MOUSE */
    uint8_t interface; /* its number, for requests */
    uint8_t endpoint;  /* interrupt IN endpoint address */
    uint16_t max_packet;
    uint8_t interval; /* bInterval, as the device gives it */
} usb_hid_interface_t;

/*
 * Reads a configuration descriptor with everything behind it. Stores up
 * to `max` boot keyboard and mouse interfaces and returns how many.
 */
uint32_t usb_find_hid_interfaces(const uint8_t* config, uint32_t length, usb_hid_interface_t* out,
                                 uint32_t max);

#endif
