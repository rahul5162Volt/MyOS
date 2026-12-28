#include "kernel_test_input.h"

#include <stdint.h>

#include "keyboard.h"
#include "mouse.h"
#include "cpu/cpu.h"
#include "sched/thread.h"
#include "time/timer.h"

/* Keys are typed by feeding scancodes to the driver. */

static key_event_t test_event;
static volatile uint32_t test_reads;

static void test_type(const uint8_t* bytes, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        keyboard_handle_scancode(bytes[i]);
    }
}

static int test_next(uint8_t code, uint8_t flags, char ascii)
{
    key_event_t event;

    return keyboard_read_event_until(&event, timer_ticks()) && event.code == code &&
           event.flags == flags && event.ascii == ascii;
}

int test_input_key_events(void)
{
    static const uint8_t keys[] = {
        0x2A, 0x1E, 0x9E, 0xAA,             /* Shift+a */
        0x3A, 0x3A, 0xBA, 0x1E, 0x3A, 0xBA, /* a with Caps Lock */
        0xE0, 0x2A, 0xE0, 0x48,             /* arrow up, fake Shift */
        0xE0, 0x1D, 0x2E, 0xE0, 0x9D,       /* right Ctrl+c */
        0x38, 0xB8                          /* Alt */
    };

    keyboard_flush();
    test_type(keys, sizeof(keys));

    int ok = test_next(0x2A, KEY_SHIFT, 0) && test_next(0x1E, KEY_SHIFT, 'A') &&
             test_next(0x1E, KEY_SHIFT | KEY_RELEASED, 'A') && test_next(0x2A, KEY_RELEASED, 0) &&
             test_next(0x3A, KEY_CAPS_LOCK, 0) && test_next(0x3A, KEY_CAPS_LOCK, 0) &&
             test_next(0x3A, KEY_CAPS_LOCK | KEY_RELEASED, 0) &&
             test_next(0x1E, KEY_CAPS_LOCK, 'A') && test_next(0x3A, 0, 0) &&
             test_next(0x3A, KEY_RELEASED, 0) && test_next(0x48, KEY_EXTENDED, 0) &&
             test_next(0x1D, KEY_EXTENDED | KEY_CTRL, 0) && test_next(0x2E, KEY_CTRL, 'c') &&
             test_next(0x1D, KEY_EXTENDED | KEY_RELEASED, 0) && test_next(0x38, KEY_ALT, 0) &&
             test_next(0x38, KEY_RELEASED, 0);

    keyboard_flush();

    return ok;
}

static void test_reader(void* argument)
{
    (void)argument;

    keyboard_read_event(&test_event);
    ++test_reads;
}

int test_input_blocking_read(void)
{
    static const uint8_t key[] = {0x10};
    static const uint8_t release[] = {0x90};

    keyboard_flush();
    test_reads = 0;

    /* With nothing typed, a timed read ends on time. */
    key_event_t event;
    uint64_t start = timer_ticks();
    int ok = !keyboard_read_event_until(&event, start + 5) && timer_ticks() >= start + 5;

    thread_t* reader = thread_create("reader", test_reader, 0);

    if (reader == 0)
    {
        return 0;
    }

    timer_sleep_ms(20);

    uint64_t ticks = reader->ticks_run;

    timer_sleep_ms(100);

    /* It sleeps: no key, no CPU time. */
    ok = ok && test_reads == 0 && reader->state == THREAD_BLOCKED && reader->ticks_run == ticks;

    test_type(key, 1);
    thread_join(reader);

    ok = ok && test_reads == 1 && test_event.ascii == 'q';

    test_type(release, 1);
    keyboard_flush();

    return ok;
}

int test_input_killed_reader(void)
{
    static const uint8_t key[] = {0x11, 0x91};

    keyboard_flush();
    test_reads = 0;

    thread_t* killed = thread_create("reader", test_reader, 0);
    thread_t* other = thread_create("reader", test_reader, 0);

    if (killed == 0 || other == 0)
    {
        return 0;
    }

    timer_sleep_ms(20);

    thread_kill(killed);
    thread_join(killed);

    test_type(key, 1);
    thread_join(other);

    int ok = test_reads == 1 && test_event.ascii == 'w';

    test_type(key + 1, 1);
    keyboard_flush();

    return ok;
}

/* Feeds a packet's bytes to `decoder`; true only if the last completes it. */
static int test_packet(mouse_decoder_t* decoder, uint8_t first, uint8_t x, uint8_t y,
                       mouse_event_t* event)
{
    return !mouse_decode(decoder, first, event) && !mouse_decode(decoder, x, event) &&
           mouse_decode(decoder, y, event);
}

static int test_moved(const mouse_event_t* event, int dx, int dy, uint8_t buttons)
{
    return event->dx == dx && event->dy == dy && event->buttons == buttons;
}

int test_input_mouse_packets(void)
{
    mouse_decoder_t decoder = {0};
    mouse_event_t event;

    int ok =
        test_packet(&decoder, 0x09, 5, 3, &event) && test_moved(&event, 5, -3, MOUSE_BUTTON_LEFT);

    /* Negative movement: -1 right, -256 up. */
    ok = ok && test_packet(&decoder, 0x3E, 0xFF, 0x00, &event) &&
         test_moved(&event, -1, 256, MOUSE_BUTTON_RIGHT | MOUSE_BUTTON_MIDDLE);

    /* Overflow: the buttons count, the movement doesn't. */
    ok = ok && test_packet(&decoder, 0x49, 200, 200, &event) &&
         test_moved(&event, 0, 0, MOUSE_BUTTON_LEFT);

    /* A stray byte without bit 3 is skipped. */
    ok = ok && !mouse_decode(&decoder, 0x00, &event) && test_packet(&decoder, 0x08, 1, 0, &event) &&
         test_moved(&event, 1, 0, 0);

    return ok;
}

int test_input_mouse_events(void)
{
    /* Interrupts off, so a real mouse can't mix its bytes in. */
    uint32_t flags = cpu_irq_save();
    mouse_event_t event;
    mouse_event_t state;
    uint16_t width;
    uint16_t height;

    mouse_get_bounds(&width, &height);
    mouse_flush();

    /* Far left and up, then 10 right and 20 down. */
    for (int i = 0; i < 8; ++i)
    {
        mouse_handle_byte(0x18);
        mouse_handle_byte(0x00);
        mouse_handle_byte(0xFF);
    }

    mouse_handle_byte(0x29);
    mouse_handle_byte(10);
    mouse_handle_byte((uint8_t)-20);

    int ok = 1;

    for (int i = 0; i < 9; ++i)
    {
        ok = ok && mouse_read_event_until(&event, 0);
    }

    mouse_get_state(&state);

    ok = ok && event.x == 10 && event.y == 20 && event.buttons == MOUSE_BUTTON_LEFT &&
         state.x == 10 && state.y == 20 && !mouse_read_event_until(&event, 0);

    /* Back to the middle. */
    mouse_set_bounds(width, height);
    mouse_flush();
    cpu_irq_restore(flags);

    return ok;
}
