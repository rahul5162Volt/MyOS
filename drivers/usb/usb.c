#include "usb.h"

#define USB_DESCRIPTOR_INTERFACE 4
#define USB_DESCRIPTOR_ENDPOINT  5

#define USB_CLASS_HID         3
#define USB_HID_BOOT_SUBCLASS 1

#define USB_ENDPOINT_IN        0x80
#define USB_ENDPOINT_TYPE      0x03
#define USB_ENDPOINT_INTERRUPT 0x03

uint32_t usb_find_hid_interfaces(const uint8_t* config, uint32_t length, usb_hid_interface_t* out,
                                 uint32_t max)
{
    uint32_t count = 0;
    usb_hid_interface_t current = {0};

    /* Each descriptor starts with its length and type. */
    for (uint32_t at = 0; at + 2 <= length; at += config[at])
    {
        const uint8_t* d = config + at;

        if (d[0] < 2 || at + d[0] > length)
        {
            break;
        }

        if (d[1] == USB_DESCRIPTOR_INTERFACE && d[0] >= 9)
        {
            int boot = d[3] == 0 && d[5] == USB_CLASS_HID && d[6] == USB_HID_BOOT_SUBCLASS &&
                       (d[7] == USB_HID_KEYBOARD || d[7] == USB_HID_MOUSE);

            current.protocol = boot ? d[7] : 0;
            current.interface = d[2];
        }
        else if (d[1] == USB_DESCRIPTOR_ENDPOINT && d[0] >= 7 && current.protocol != 0 &&
                 (d[2] & USB_ENDPOINT_IN) && (d[3] & USB_ENDPOINT_TYPE) == USB_ENDPOINT_INTERRUPT &&
                 count < max)
        {
            current.endpoint = d[2];
            current.max_packet = (uint16_t)((d[4] | (d[5] << 8)) & 0x7FF);
            current.interval = d[6];

            if (current.max_packet != 0)
            {
                out[count++] = current;
                current.protocol = 0; /* one endpoint per interface */
            }
        }
    }

    return count;
}
