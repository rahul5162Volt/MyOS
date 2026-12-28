#include "ps2.h"

#include <stdint.h>

#include "io.h"
#include "keyboard.h"
#include "kprintf.h"
#include "mouse.h"

#define PS2_DATA_PORT    0x60
#define PS2_STATUS_PORT  0x64
#define PS2_COMMAND_PORT 0x64

#define PS2_STATUS_OUTPUT_FULL 0x01
#define PS2_STATUS_INPUT_FULL  0x02
#define PS2_STATUS_FROM_MOUSE  0x20

#define PS2_READ_CONFIG      0x20
#define PS2_WRITE_CONFIG     0x60
#define PS2_DISABLE_MOUSE    0xA7
#define PS2_ENABLE_MOUSE     0xA8
#define PS2_DISABLE_KEYBOARD 0xAD
#define PS2_ENABLE_KEYBOARD  0xAE
#define PS2_TO_MOUSE         0xD4

#define PS2_CONFIG_MOUSE_IRQ      0x02
#define PS2_CONFIG_MOUSE_DISABLED 0x20

#define MOUSE_SET_DEFAULTS     0xF6
#define MOUSE_ENABLE_REPORTING 0xF4
#define MOUSE_ACK              0xFA

/* Status reads before giving up: each takes about a microsecond. */
#define PS2_TIMEOUT 100000

/* Waits until the controller takes another byte. */
static int ps2_wait_write(void)
{
    for (uint32_t i = 0; i < PS2_TIMEOUT; ++i)
    {
        if ((inb(PS2_STATUS_PORT) & PS2_STATUS_INPUT_FULL) == 0)
        {
            return 1;
        }
    }

    return 0;
}

static int ps2_command(uint8_t command)
{
    if (!ps2_wait_write())
    {
        return 0;
    }

    outb(PS2_COMMAND_PORT, command);

    return 1;
}

static int ps2_write(uint8_t data)
{
    if (!ps2_wait_write())
    {
        return 0;
    }

    outb(PS2_DATA_PORT, data);

    return 1;
}

/* The next byte from the controller, or -1. */
static int ps2_read(void)
{
    for (uint32_t i = 0; i < PS2_TIMEOUT; ++i)
    {
        if (inb(PS2_STATUS_PORT) & PS2_STATUS_OUTPUT_FULL)
        {
            return inb(PS2_DATA_PORT);
        }
    }

    return -1;
}

static void ps2_drain(void)
{
    for (int i = 0; i < 32 && (inb(PS2_STATUS_PORT) & PS2_STATUS_OUTPUT_FULL); ++i)
    {
        (void)inb(PS2_DATA_PORT);
    }
}

static int ps2_mouse_command(uint8_t command)
{
    return ps2_command(PS2_TO_MOUSE) && ps2_write(command) && ps2_read() == MOUSE_ACK;
}

/* Both ports must be quiet: a key press would look like a reply. */
static int ps2_start_mouse(void)
{
    if (!ps2_command(PS2_READ_CONFIG))
    {
        return 0;
    }

    int config = ps2_read();

    if (config < 0)
    {
        return 0;
    }

    uint8_t with_mouse = (uint8_t)((config | PS2_CONFIG_MOUSE_IRQ) & ~PS2_CONFIG_MOUSE_DISABLED);

    if (ps2_command(PS2_WRITE_CONFIG) && ps2_write(with_mouse) && ps2_command(PS2_ENABLE_MOUSE) &&
        ps2_mouse_command(MOUSE_SET_DEFAULTS) && ps2_mouse_command(MOUSE_ENABLE_REPORTING))
    {
        return 1;
    }

    /* No mouse: put things back. */
    if (ps2_command(PS2_WRITE_CONFIG))
    {
        ps2_write((uint8_t)config);
    }

    ps2_command(PS2_DISABLE_MOUSE);

    return 0;
}

void ps2_initialize(void)
{
    keyboard_register();

    /* An absent controller reads as all ones. */
    if (inb(PS2_STATUS_PORT) == 0xFF)
    {
        kprintf("No PS/2 controller\n");
        return;
    }

    ps2_command(PS2_DISABLE_KEYBOARD);
    ps2_command(PS2_DISABLE_MOUSE);
    ps2_drain();

    int found = ps2_start_mouse();

    ps2_command(PS2_ENABLE_KEYBOARD);

    if (found)
    {
        mouse_register();
    }

    kprintf(found ? "PS/2 mouse ready (IRQ12)\n" : "No PS/2 mouse\n");
}

void ps2_irq_handler(void)
{
    uint8_t status = inb(PS2_STATUS_PORT);

    if ((status & PS2_STATUS_OUTPUT_FULL) == 0)
    {
        return;
    }

    uint8_t byte = inb(PS2_DATA_PORT);

    if (status & PS2_STATUS_FROM_MOUSE)
    {
        mouse_handle_byte(byte);
    }
    else
    {
        keyboard_handle_scancode(byte);
    }
}
