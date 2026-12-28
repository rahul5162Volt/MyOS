#include "keyboard.h"

#include "cpu/cpu.h"
#include "sync/sync.h"
#include "time/timer.h"

#define KEYBOARD_DATA_PORT       0x60
#define KEYBOARD_STATUS_PORT     0x64
#define KEYBOARD_EXTENDED_PREFIX 0xE0
#define KEYBOARD_RELEASE_BIT     0x80

#define KEYBOARD_LEFT_SHIFT  0x2A
#define KEYBOARD_RIGHT_SHIFT 0x36
#define KEYBOARD_CTRL        0x1D /* right: extended */
#define KEYBOARD_ALT         0x38 /* right: extended */
#define KEYBOARD_CAPS_LOCK   0x3A

#define KEYBOARD_ARROW_LEFT  0x4B
#define KEYBOARD_ARROW_RIGHT 0x4D
#define KEYBOARD_ARROW_UP    0x48
#define KEYBOARD_ARROW_DOWN  0x50

#define KEYBOARD_DELETE 0x53

#define KEYBOARD_HOME 0x47
#define KEYBOARD_END  0x4F

/* Modifier keys held down, left and right apart. */
#define HELD_LEFT_SHIFT  0x01
#define HELD_RIGHT_SHIFT 0x02
#define HELD_LEFT_CTRL   0x04
#define HELD_RIGHT_CTRL  0x08
#define HELD_LEFT_ALT    0x10
#define HELD_RIGHT_ALT   0x20

#define KEYBOARD_QUEUE_SIZE 32

/* Shared with the interrupt: touch only with interrupts off. */
static key_event_t keyboard_queue[KEYBOARD_QUEUE_SIZE];
static unsigned int keyboard_queue_head = 0;
static unsigned int keyboard_queue_tail = 0;
static wait_queue_t keyboard_readers;

static uint8_t keyboard_held = 0;
static int keyboard_extended = 0;
static int keyboard_caps_lock = 0;
static int keyboard_caps_lock_held = 0;

/* Flags of the last event read. */
static uint8_t keyboard_read_flags = 0;

static unsigned char inb(unsigned short port)
{
    unsigned char value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static char keyboard_character(uint8_t scancode, uint8_t flags)
{
    /* Laid out like the keyboard. */
    /* clang-format off */
    static const char normal[128] = {
        [0x02] = '1', [0x03] = '2', [0x04] = '3', [0x05] = '4',
        [0x06] = '5', [0x07] = '6', [0x08] = '7', [0x09] = '8',
        [0x0A] = '9', [0x0B] = '0', [0x0C] = '-', [0x0D] = '=',
        [0x10] = 'q', [0x11] = 'w', [0x12] = 'e', [0x13] = 'r',
        [0x14] = 't', [0x15] = 'y', [0x16] = 'u', [0x17] = 'i',
        [0x18] = 'o', [0x19] = 'p', [0x1A] = '[', [0x1B] = ']',
        [0x1E] = 'a', [0x1F] = 's', [0x20] = 'd', [0x21] = 'f',
        [0x22] = 'g', [0x23] = 'h', [0x24] = 'j', [0x25] = 'k',
        [0x26] = 'l', [0x27] = ';', [0x28] = '\'', [0x29] = '`',
        [0x2B] = '\\', [0x2C] = 'z', [0x2D] = 'x', [0x2E] = 'c',
        [0x2F] = 'v', [0x30] = 'b', [0x31] = 'n', [0x32] = 'm',
        [0x33] = ',', [0x34] = '.', [0x35] = '/', [0x39] = ' ',
        [0x37] = '*', [0x4A] = '-', [0x4E] = '+'
    };
    /* clang-format on */

    /* Laid out like the keyboard. */
    /* clang-format off */
    static const char shifted[128] = {
        [0x02] = '!', [0x03] = '@', [0x04] = '#', [0x05] = '$',
        [0x06] = '%', [0x07] = '^', [0x08] = '&', [0x09] = '*',
        [0x0A] = '(', [0x0B] = ')', [0x0C] = '_', [0x0D] = '+',
        [0x10] = 'Q', [0x11] = 'W', [0x12] = 'E', [0x13] = 'R',
        [0x14] = 'T', [0x15] = 'Y', [0x16] = 'U', [0x17] = 'I',
        [0x18] = 'O', [0x19] = 'P', [0x1A] = '{', [0x1B] = '}',
        [0x1E] = 'A', [0x1F] = 'S', [0x20] = 'D', [0x21] = 'F',
        [0x22] = 'G', [0x23] = 'H', [0x24] = 'J', [0x25] = 'K',
        [0x26] = 'L', [0x27] = ':', [0x28] = '"', [0x29] = '~',
        [0x2B] = '|', [0x2C] = 'Z', [0x2D] = 'X', [0x2E] = 'C',
        [0x2F] = 'V', [0x30] = 'B', [0x31] = 'N', [0x32] = 'M',
        [0x33] = '<', [0x34] = '>', [0x35] = '?', [0x39] = ' ',
        [0x37] = '*', [0x4A] = '-', [0x4E] = '+'
    };
    /* clang-format on */

    if (scancode >= 128)
    {
        return '\0';
    }

    int shift_pressed = (flags & KEY_SHIFT) != 0;
    int is_letter = (scancode >= 0x10 && scancode <= 0x19) ||
                    (scancode >= 0x1E && scancode <= 0x26) ||
                    (scancode >= 0x2C && scancode <= 0x32);

    if (is_letter)
    {
        int uppercase = shift_pressed != ((flags & KEY_CAPS_LOCK) != 0);
        return uppercase ? shifted[scancode] : normal[scancode];
    }

    return shift_pressed ? shifted[scancode] : normal[scancode];
}

static uint8_t keyboard_modifier(uint8_t code, int extended)
{
    switch (code)
    {
        case KEYBOARD_LEFT_SHIFT:
            return HELD_LEFT_SHIFT;
        case KEYBOARD_RIGHT_SHIFT:
            return HELD_RIGHT_SHIFT;
        case KEYBOARD_CTRL:
            return extended ? HELD_RIGHT_CTRL : HELD_LEFT_CTRL;
        case KEYBOARD_ALT:
            return extended ? HELD_RIGHT_ALT : HELD_LEFT_ALT;
        default:
            return 0;
    }
}

void keyboard_handle_scancode(uint8_t byte)
{
    uint32_t irq_flags = cpu_irq_save();

    if (byte == KEYBOARD_EXTENDED_PREFIX)
    {
        keyboard_extended = 1;
        cpu_irq_restore(irq_flags);
        return;
    }

    int extended = keyboard_extended;
    int released = (byte & KEYBOARD_RELEASE_BIT) != 0;
    uint8_t code = byte & ~KEYBOARD_RELEASE_BIT;

    keyboard_extended = 0;

    /* Some extended keys come wrapped in a fake Shift; drop it. */
    if (extended && (code == KEYBOARD_LEFT_SHIFT || code == KEYBOARD_RIGHT_SHIFT))
    {
        cpu_irq_restore(irq_flags);
        return;
    }

    uint8_t modifier = keyboard_modifier(code, extended);

    if (released)
    {
        keyboard_held &= (uint8_t)~modifier;
    }
    else
    {
        keyboard_held |= modifier;
    }

    if (code == KEYBOARD_CAPS_LOCK)
    {
        /* Held down, the key repeats: toggle only once. */
        if (!released && !keyboard_caps_lock_held)
        {
            keyboard_caps_lock = !keyboard_caps_lock;
        }

        keyboard_caps_lock_held = !released;
    }

    key_event_t event;

    event.code = code;
    event.flags = (uint8_t)((released ? KEY_RELEASED : 0) | (extended ? KEY_EXTENDED : 0) |
                            (keyboard_held & (HELD_LEFT_SHIFT | HELD_RIGHT_SHIFT) ? KEY_SHIFT : 0) |
                            (keyboard_held & (HELD_LEFT_CTRL | HELD_RIGHT_CTRL) ? KEY_CTRL : 0) |
                            (keyboard_held & (HELD_LEFT_ALT | HELD_RIGHT_ALT) ? KEY_ALT : 0) |
                            (keyboard_caps_lock ? KEY_CAPS_LOCK : 0));
    event.ascii = keyboard_character(code, event.flags);

    unsigned int next_head = (keyboard_queue_head + 1) % KEYBOARD_QUEUE_SIZE;

    /* Full: the new event is lost. Modifiers stay right regardless. */
    if (next_head != keyboard_queue_tail)
    {
        keyboard_queue[keyboard_queue_head] = event;
        keyboard_queue_head = next_head;

        /* All of them, so a reader killed just now can't eat the wake. */
        wait_queue_wake_all(&keyboard_readers);
    }

    cpu_irq_restore(irq_flags);
}

/* Interrupts must be off. */
static void keyboard_take(key_event_t* event)
{
    *event = keyboard_queue[keyboard_queue_tail];
    keyboard_queue_tail = (keyboard_queue_tail + 1) % KEYBOARD_QUEUE_SIZE;
    keyboard_read_flags = event->flags;
}

void keyboard_read_event(key_event_t* event)
{
    uint32_t flags = cpu_irq_save();

    while (keyboard_queue_head == keyboard_queue_tail)
    {
        wait_queue_sleep(&keyboard_readers);
    }

    keyboard_take(event);
    cpu_irq_restore(flags);
}

int keyboard_read_event_until(key_event_t* event, uint64_t wake_tick)
{
    uint32_t flags = cpu_irq_save();
    int found = 1;

    while (keyboard_queue_head == keyboard_queue_tail && found)
    {
        if (timer_ticks() >= wake_tick)
        {
            found = 0;
        }
        else
        {
            wait_queue_sleep_until(&keyboard_readers, wake_tick);
        }
    }

    if (found)
    {
        keyboard_take(event);
    }

    cpu_irq_restore(flags);

    return found;
}

int keyboard_pending(void)
{
    uint32_t flags = cpu_irq_save();
    int pending = keyboard_queue_head != keyboard_queue_tail;
    cpu_irq_restore(flags);

    return pending;
}

void keyboard_flush(void)
{
    uint32_t flags = cpu_irq_save();
    keyboard_queue_tail = keyboard_queue_head;
    keyboard_read_flags = 0;
    cpu_irq_restore(flags);
}

char keyboard_scancode_to_ascii(unsigned char scancode)
{
    return keyboard_character(scancode, keyboard_read_flags);
}

int keyboard_is_enter(unsigned char scancode)
{
    return scancode == 0x1C;
}
int keyboard_is_backspace(unsigned char scancode)
{
    return scancode == 0x0E;
}
int keyboard_is_delete(unsigned char scancode)
{
    return scancode == KEYBOARD_DELETE;
}
int keyboard_is_tab(unsigned char scancode)
{
    return scancode == 0x0F;
}

int keyboard_is_shift_pressed(void)
{
    return (keyboard_read_flags & KEY_SHIFT) != 0;
}
int keyboard_is_ctrl_pressed(void)
{
    return (keyboard_read_flags & KEY_CTRL) != 0;
}

int keyboard_is_arrow_left(unsigned char scancode)
{
    return scancode == KEYBOARD_ARROW_LEFT;
}
int keyboard_is_arrow_right(unsigned char scancode)
{
    return scancode == KEYBOARD_ARROW_RIGHT;
}
int keyboard_is_arrow_up(unsigned char scancode)
{
    return scancode == KEYBOARD_ARROW_UP;
}
int keyboard_is_arrow_down(unsigned char scancode)
{
    return scancode == KEYBOARD_ARROW_DOWN;
}
int keyboard_is_home(unsigned char scancode)
{
    return scancode == KEYBOARD_HOME;
}
int keyboard_is_end(unsigned char scancode)
{
    return scancode == KEYBOARD_END;
}

void keyboard_irq_handler(void)
{
    if ((inb(KEYBOARD_STATUS_PORT) & 0x01) == 0)
    {
        return;
    }

    keyboard_handle_scancode(inb(KEYBOARD_DATA_PORT));
}
