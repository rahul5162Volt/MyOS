#include "usb_hid.h"

#include "keyboard.h"
#include "lib/string.h"
#include "mouse.h"
#include "time/timer.h"

#define REPEAT_DELAY    (TIMER_HZ / 2)
#define REPEAT_INTERVAL (TIMER_HZ / 25)

#define USAGE_FIRST_KEY 0x04 /* below: no key, or an error */
#define USAGE_ROLLOVER  0x01 /* too many keys to tell */

#define E 0x80 /* the code has the extended prefix */

/* Set 1 scancode of each usage; 0 is a key without one. */
static const uint8_t usage_codes[] = {
    /* clang-format off */
    /* 00 */ 0,      0,      0,      0,      0x1E,   0x30,   0x2E,   0x20,
    /* 08 */ 0x12,   0x21,   0x22,   0x23,   0x17,   0x24,   0x25,   0x26,
    /* 10 */ 0x32,   0x31,   0x18,   0x19,   0x10,   0x13,   0x1F,   0x14,
    /* 18 */ 0x16,   0x2F,   0x11,   0x2D,   0x15,   0x2C,   0x02,   0x03,
    /* 20 */ 0x04,   0x05,   0x06,   0x07,   0x08,   0x09,   0x0A,   0x0B,
    /* 28 */ 0x1C,   0x01,   0x0E,   0x0F,   0x39,   0x0C,   0x0D,   0x1A,
    /* 30 */ 0x1B,   0x2B,   0x2B,   0x27,   0x28,   0x29,   0x33,   0x34,
    /* 38 */ 0x35,   0x3A,   0x3B,   0x3C,   0x3D,   0x3E,   0x3F,   0x40,
    /* 40 */ 0x41,   0x42,   0x43,   0x44,   0x57,   0x58,   E|0x37, 0x46,
    /* 48 */ 0,      E|0x52, E|0x47, E|0x49, E|0x53, E|0x4F, E|0x51, E|0x4D,
    /* 50 */ E|0x4B, E|0x50, E|0x48, 0x45,   E|0x35, 0x37,   0x4A,   0x4E,
    /* 58 */ E|0x1C, 0x4F,   0x50,   0x51,   0x4B,   0x4C,   0x4D,   0x47,
    /* 60 */ 0x48,   0x49,   0x52,   0x53,   0x56,   E|0x5D,
    /* clang-format on */
};

/* One per bit of the modifier byte: Ctrl, Shift, Alt, GUI; left, right. */
static const uint8_t modifier_codes[8] = {0x1D,     0x2A, 0x38,     E | 0x5B,
                                          E | 0x1D, 0x36, E | 0x38, E | 0x5C};

static void send(uint8_t code, int released)
{
    if (code != 0)
    {
        keyboard_handle_key(code & ~E, (code & E) != 0, released);
    }
}

static uint8_t code_of(uint8_t usage)
{
    return usage < sizeof(usage_codes) ? usage_codes[usage] : 0;
}

static int holds(const uint8_t* keys, uint8_t usage)
{
    for (uint32_t i = 0; i < USB_HID_KEYS; ++i)
    {
        if (keys[i] == usage)
        {
            return 1;
        }
    }

    return 0;
}

void usb_keyboard_report(usb_keyboard_t* keyboard, const uint8_t* report, uint32_t length,
                         uint64_t now)
{
    if (length < USB_HID_KEYBOARD_REPORT || report[2] == USAGE_ROLLOVER)
    {
        return;
    }

    uint8_t modifiers = report[0];
    const uint8_t* keys = report + 2;

    for (uint32_t i = 0; i < USB_HID_KEYS; ++i)
    {
        uint8_t usage = keyboard->keys[i];

        if (usage >= USAGE_FIRST_KEY && !holds(keys, usage))
        {
            send(code_of(usage), 1);

            if (usage == keyboard->repeat_usage)
            {
                keyboard->repeat_usage = 0;
            }
        }
    }

    for (uint32_t i = 0; i < 8; ++i)
    {
        uint8_t bit = (uint8_t)(1u << i);

        if ((modifiers ^ keyboard->modifiers) & bit)
        {
            send(modifier_codes[i], !(modifiers & bit));
        }
    }

    for (uint32_t i = 0; i < USB_HID_KEYS; ++i)
    {
        uint8_t usage = keys[i];

        if (usage >= USAGE_FIRST_KEY && !holds(keyboard->keys, usage))
        {
            send(code_of(usage), 0);
            keyboard->repeat_usage = usage;
            keyboard->repeat_tick = now + REPEAT_DELAY;
        }
    }

    keyboard->modifiers = modifiers;
    memcpy(keyboard->keys, keys, USB_HID_KEYS);
}

void usb_keyboard_repeat(usb_keyboard_t* keyboard, uint64_t now)
{
    if (keyboard->repeat_usage != 0 && now >= keyboard->repeat_tick)
    {
        send(code_of(keyboard->repeat_usage), 0);
        keyboard->repeat_tick = now + REPEAT_INTERVAL;
    }
}

void usb_keyboard_release(usb_keyboard_t* keyboard)
{
    static const uint8_t nothing[USB_HID_KEYBOARD_REPORT];

    usb_keyboard_report(keyboard, nothing, sizeof(nothing), 0);
}

void usb_mouse_report(const uint8_t* report, uint32_t length)
{
    if (length >= 3)
    {
        /* Buttons in the order of MOUSE_BUTTON_*, then signed movement. */
        mouse_move((int8_t)report[1], (int8_t)report[2], report[0] & 0x07);
    }
}
