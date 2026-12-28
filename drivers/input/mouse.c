#include "mouse.h"

#include "cpu/cpu.h"
#include "input.h"
#include "time/timer.h"

/* First byte of a packet. */
#define MOUSE_PACKET_BUTTONS    0x07
#define MOUSE_PACKET_ALWAYS_SET 0x08
#define MOUSE_PACKET_X_NEGATIVE 0x10
#define MOUSE_PACKET_Y_NEGATIVE 0x20
#define MOUSE_PACKET_OVERFLOW   0xC0

/* A packet's bytes come together; after this pause a new one starts. */
#define MOUSE_PACKET_TIMEOUT (TIMER_HZ / 10)

#define MOUSE_QUEUE_SIZE 64

static mouse_event_t mouse_events[MOUSE_QUEUE_SIZE];
static input_queue_t mouse_queue = INPUT_QUEUE(mouse_events);
static const input_device_t mouse_device = {"PS/2 mouse", &mouse_queue};

/* Shared with the interrupt: touch only with interrupts off. */
static mouse_decoder_t mouse_decoder;
static mouse_event_t mouse_state;
static uint64_t mouse_last_byte_tick;
static int mouse_width = 1024;
static int mouse_height = 768;

int mouse_decode(mouse_decoder_t* decoder, uint8_t byte, mouse_event_t* event)
{
    /* Bit 3 marks a first byte: skip others to get back in step. */
    if (decoder->count == 0 && !(byte & MOUSE_PACKET_ALWAYS_SET))
    {
        return 0;
    }

    decoder->bytes[decoder->count++] = byte;

    if (decoder->count < 3)
    {
        return 0;
    }

    decoder->count = 0;

    uint8_t first = decoder->bytes[0];

    /* The movement is meaningless after an overflow. */
    if (first & MOUSE_PACKET_OVERFLOW)
    {
        event->dx = 0;
        event->dy = 0;
    }
    else
    {
        /* 9-bit values: the sign bits are in the first byte. */
        int x = decoder->bytes[1] - ((first & MOUSE_PACKET_X_NEGATIVE) ? 256 : 0);
        int y = decoder->bytes[2] - ((first & MOUSE_PACKET_Y_NEGATIVE) ? 256 : 0);

        event->dx = (int16_t)x;
        event->dy = (int16_t)-y; /* the mouse counts upwards */
    }

    event->buttons = first & MOUSE_PACKET_BUTTONS;

    return 1;
}

static int16_t mouse_clamp(int value, int limit)
{
    if (value < 0)
    {
        return 0;
    }

    return (int16_t)(value < limit ? value : limit - 1);
}

void mouse_register(void)
{
    input_register(&mouse_device);
}

void mouse_register_usb(void)
{
    static const input_device_t usb_mouse = {"USB mouse", &mouse_queue};

    input_register(&usb_mouse);
}

void mouse_set_bounds(uint16_t width, uint16_t height)
{
    uint32_t flags = cpu_irq_save();

    mouse_width = width;
    mouse_height = height;
    mouse_state = (mouse_event_t){.x = (int16_t)(width / 2), .y = (int16_t)(height / 2)};
    mouse_decoder.count = 0;

    cpu_irq_restore(flags);
}

void mouse_get_bounds(uint16_t* width, uint16_t* height)
{
    *width = (uint16_t)mouse_width;
    *height = (uint16_t)mouse_height;
}

void mouse_get_state(mouse_event_t* state)
{
    uint32_t flags = cpu_irq_save();
    *state = mouse_state;
    cpu_irq_restore(flags);
}

void mouse_handle_byte(uint8_t byte)
{
    uint32_t flags = cpu_irq_save();
    uint64_t now = timer_ticks();

    if (now - mouse_last_byte_tick > MOUSE_PACKET_TIMEOUT)
    {
        mouse_decoder.count = 0;
    }

    mouse_last_byte_tick = now;

    mouse_event_t event;

    if (mouse_decode(&mouse_decoder, byte, &event))
    {
        mouse_move(event.dx, event.dy, event.buttons);
    }

    cpu_irq_restore(flags);
}

void mouse_move(int dx, int dy, uint8_t buttons)
{
    uint32_t flags = cpu_irq_save();
    mouse_event_t event = {.dx = (int16_t)dx, .dy = (int16_t)dy, .buttons = buttons};

    event.x = mouse_clamp(mouse_state.x + dx, mouse_width);
    event.y = mouse_clamp(mouse_state.y + dy, mouse_height);
    mouse_state = event;
    input_queue_push(&mouse_queue, &event);

    cpu_irq_restore(flags);
}

void mouse_read_event(mouse_event_t* event)
{
    input_queue_read(&mouse_queue, event);
}

int mouse_read_event_until(mouse_event_t* event, uint64_t wake_tick)
{
    return input_queue_read_until(&mouse_queue, event, wake_tick);
}

void mouse_flush(void)
{
    input_queue_flush(&mouse_queue);
}
