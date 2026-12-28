#include "kernel_test_usb.h"

#include "cpu/cpu.h"
#include "keyboard.h"
#include "mouse.h"
#include "pci.h"
#include "time/timer.h"
#include "usb.h"
#include "usb_hid.h"
#include "xhci.h"

/* Whether the next queued event is this key with these flags. */
static int test_next(uint8_t code, uint8_t flags, char ascii)
{
    key_event_t event;

    return keyboard_read_event_until(&event, timer_ticks()) && event.code == code &&
           event.flags == flags && event.ascii == ascii;
}

static void test_report(usb_keyboard_t* keyboard, uint8_t modifiers, uint8_t first, uint8_t second)
{
    uint8_t report[USB_HID_KEYBOARD_REPORT] = {modifiers, 0, first, second};

    usb_keyboard_report(keyboard, report, sizeof(report), 0);
}

static int test_queue_empty(void)
{
    return !keyboard_pending();
}

int test_usb_keyboard(void)
{
    /* Interrupts off, so a real keyboard can't mix its keys in. */
    uint32_t irq = cpu_irq_save();
    usb_keyboard_t keyboard = {0};

    keyboard_flush();

    /* Shift, then "a" with it, then both let go. */
    test_report(&keyboard, 0x02, 0, 0);
    test_report(&keyboard, 0x02, 0x04, 0);
    test_report(&keyboard, 0x00, 0, 0);

    int ok = test_next(0x2A, KEY_SHIFT, 0) && test_next(0x1E, KEY_SHIFT, 'A') &&
             test_next(0x1E, KEY_SHIFT | KEY_RELEASED, 'A') && test_next(0x2A, KEY_RELEASED, 0);

    /* A second key while the first is held makes one event; the up arrow. */
    test_report(&keyboard, 0, 0x1E, 0);
    test_report(&keyboard, 0, 0x1E, 0x52);
    ok = ok && test_next(0x02, 0, '1') && test_next(0x48, KEY_EXTENDED, 0) && test_queue_empty();

    /* Too many keys at once says nothing about any of them. */
    test_report(&keyboard, 0, 0x01, 0x01);
    ok = ok && test_queue_empty();

    usb_keyboard_release(&keyboard);
    ok = ok && test_next(0x02, KEY_RELEASED, '1') &&
         test_next(0x48, KEY_EXTENDED | KEY_RELEASED, 0) && test_queue_empty();

    cpu_irq_restore(irq);

    return ok;
}

int test_usb_key_repeat(void)
{
    uint32_t irq = cpu_irq_save();
    usb_keyboard_t keyboard = {0};

    keyboard_flush();
    test_report(&keyboard, 0, 0x04, 0);
    int ok = test_next(0x1E, 0, 'a');

    /* Nothing before half a second, then again and again. */
    usb_keyboard_repeat(&keyboard, TIMER_HZ / 2 - 1);
    ok = ok && test_queue_empty();
    usb_keyboard_repeat(&keyboard, TIMER_HZ / 2);
    usb_keyboard_repeat(&keyboard, TIMER_HZ);
    ok = ok && test_next(0x1E, 0, 'a') && test_next(0x1E, 0, 'a');

    usb_keyboard_release(&keyboard);
    usb_keyboard_repeat(&keyboard, 10 * TIMER_HZ);
    ok = ok && test_next(0x1E, KEY_RELEASED, 'a') && test_queue_empty();

    cpu_irq_restore(irq);

    return ok;
}

int test_usb_mouse(void)
{
    uint32_t irq = cpu_irq_save();
    mouse_event_t event;
    uint16_t width;
    uint16_t height;

    mouse_get_bounds(&width, &height);
    mouse_set_bounds(width, height);
    mouse_flush();

    const uint8_t report[3] = {0x01, 5, (uint8_t)-7};

    usb_mouse_report(report, sizeof(report));
    usb_mouse_report(report, 2); /* too short */

    int ok = mouse_read_event_until(&event, 0) && event.dx == 5 && event.dy == -7 &&
             event.buttons == MOUSE_BUTTON_LEFT && event.x == width / 2 + 5 &&
             event.y == height / 2 - 7 && !mouse_read_event_until(&event, 0);

    mouse_set_bounds(width, height);
    mouse_flush();
    cpu_irq_restore(irq);

    return ok;
}

int test_usb_descriptors(void)
{
    /* A receiver: a keyboard, a mouse, and something that is neither. */
    static const uint8_t config[] = {
        /* clang-format off */
        9, 2, 75, 0, 3, 1, 0, 0xA0, 50,
        9, 4, 0, 0, 1, 3, 1, 1, 0,  9, 0x21, 0x11, 1, 0, 1, 0x22, 63, 0,
        7, 5, 0x81, 3, 8, 0, 10,
        9, 4, 1, 0, 1, 3, 1, 2, 0,  9, 0x21, 0x11, 1, 0, 1, 0x22, 50, 0,
        7, 5, 0x82, 3, 4, 0, 2,
        9, 4, 2, 0, 1, 3, 0, 0, 0,
        7, 5, 0x83, 3, 8, 0, 10,
        /* clang-format on */
    };
    usb_hid_interface_t found[3];
    uint32_t count = usb_find_hid_interfaces(config, sizeof(config), found, 3);

    int ok = count == 2 && found[0].protocol == USB_HID_KEYBOARD && found[0].endpoint == 0x81 &&
             found[0].max_packet == 8 && found[0].interval == 10 &&
             found[1].protocol == USB_HID_MOUSE && found[1].interface == 1 &&
             found[1].endpoint == 0x82 && found[1].max_packet == 4;

    /* Cut off in the middle of a descriptor, and a zero length. */
    static const uint8_t broken[] = {9, 4, 0, 0, 1, 3, 1, 1, 0, 0, 0};

    ok = ok && usb_find_hid_interfaces(config, 30, found, 3) == 0 &&
         usb_find_hid_interfaces(broken, sizeof(broken), found, 3) == 0;

    /* 10 ms at full speed is 2^6 * 125 us; high speed counts from 1. */
    return ok && xhci_endpoint_interval(XHCI_SPEED_FULL, 10) == 6 &&
           xhci_endpoint_interval(XHCI_SPEED_LOW, 0) == 3 &&
           xhci_endpoint_interval(XHCI_SPEED_HIGH, 7) == 6;
}

/* Every xHCI controller on the bus was taken over. */
int test_usb_controller(void)
{
    const pci_device_t* d;
    uint32_t controllers = 0;

    for (uint32_t i = 0; (d = pci_get_device(i)) != 0; ++i)
    {
        controllers += d->class_code == 0x0C && d->subclass == 0x03 && d->prog_if == 0x30;
    }

    return xhci_controller_count() == (controllers > 2 ? 2 : controllers);
}
