#include "app_window.h"

#include "cpu/cpu.h"
#include "heap.h"
#include "sched/thread.h"
#include "string.h"
#include "sync/sync.h"
#include "time/timer.h"

#define APP_WINDOW_MAX    4
#define APP_WINDOW_EVENTS 256
#define APP_WINDOW_KEYS   32

/*
 * The slots are never freed, only their output queues, so a thread
 * asleep on one can always wake up and find out that it is gone.
 */
typedef struct
{
    uint32_t id; /* 0 while free */
    uint32_t owner;
    uint32_t size;
    int closed;
    process_t* program;

    window_event_t* events;
    uint32_t event_head; /* where the next one goes */
    uint32_t event_tail; /* the oldest */
    wait_queue_t writers;

    uint32_t keys[APP_WINDOW_KEYS];
    uint32_t key_head;
    uint32_t key_tail;
    wait_queue_t readers;
} app_window_t;

static app_window_t app_windows[APP_WINDOW_MAX];
static uint32_t app_window_serial;

/* Call with interrupts off. */
static app_window_t* app_window_find(uint32_t id)
{
    for (uint32_t i = 0; i < APP_WINDOW_MAX; ++i)
    {
        if (id != 0 && app_windows[i].id == id)
        {
            return &app_windows[i];
        }
    }

    return 0;
}

static app_window_t* app_window_owned(uint32_t owner, int id)
{
    app_window_t* window = app_window_find((uint32_t)id);

    return window != 0 && window->owner == owner ? window : 0;
}

static void app_window_shut(app_window_t* window)
{
    window->closed = 1;
    wait_queue_wake_all(&window->writers);
    wait_queue_wake_all(&window->readers);
}

static void app_window_free(app_window_t* window)
{
    app_window_shut(window);
    kfree(window->events);
    window->events = 0;
    window->program = 0;
    window->id = 0;
}

void app_window_sweep(void)
{
    uint32_t flags = cpu_irq_save();

    for (uint32_t i = 0; i < APP_WINDOW_MAX; ++i)
    {
        app_window_t* window = &app_windows[i];

        if (window->id != 0 && window->closed && window->program != 0 &&
            window->program->live_threads == 0)
        {
            process_wait(window->program, 0); /* over, so this only frees */
            app_window_free(window);
        }
    }

    cpu_irq_restore(flags);
}

int app_window_create(uint32_t owner, uint32_t size)
{
    int result = SYSCALL_ERROR_BUSY;
    uint32_t flags = cpu_irq_save();

    app_window_sweep();

    for (uint32_t i = 0; i < APP_WINDOW_MAX; ++i)
    {
        app_window_t* window = &app_windows[i];

        if (window->id != 0)
        {
            continue;
        }

        window->events = (window_event_t*)kmalloc(APP_WINDOW_EVENTS * sizeof(window_event_t));

        if (window->events == 0)
        {
            result = SYSCALL_ERROR_NO_MEMORY;
            break;
        }

        /* Positive, and different each time a slot is used. */
        app_window_serial = (app_window_serial + 1) & 0x7FFFFF;
        window->id = (app_window_serial << 8) | (i + 1);
        window->owner = owner;
        window->size = size;
        window->closed = 0;
        window->event_head = window->event_tail = 0;
        window->key_head = window->key_tail = 0;
        result = (int)window->id;
        break;
    }

    cpu_irq_restore(flags);

    return result;
}

void app_window_attach(int id, process_t* program)
{
    uint32_t flags = cpu_irq_save();
    app_window_t* window = app_window_find((uint32_t)id);

    if (window != 0)
    {
        window->program = program;
        program->window = window->id;
    }

    cpu_irq_restore(flags);
}

void app_window_discard(int id)
{
    uint32_t flags = cpu_irq_save();
    app_window_t* window = app_window_find((uint32_t)id);

    if (window != 0)
    {
        app_window_free(window);
    }

    cpu_irq_restore(flags);
}

int app_window_open(uint32_t id)
{
    uint32_t flags = cpu_irq_save();
    const app_window_t* window = app_window_find(id);
    int open = window != 0 && !window->closed;

    cpu_irq_restore(flags);

    return open;
}

uint32_t app_window_size(uint32_t id)
{
    uint32_t flags = cpu_irq_save();
    const app_window_t* window = app_window_find(id);
    uint32_t size = window != 0 ? window->size : 0;

    cpu_irq_restore(flags);

    return size;
}

/*
 * The place for one more event, after waiting for room; 0 once closed.
 * Call with interrupts off.
 */
static window_event_t* app_window_room(uint32_t id)
{
    for (;;)
    {
        app_window_t* window = app_window_find(id);

        if (window == 0 || window->closed)
        {
            return 0;
        }

        uint32_t next = (window->event_head + 1) % APP_WINDOW_EVENTS;

        if (next != window->event_tail)
        {
            window_event_t* event = &window->events[window->event_head];

            window->event_head = next;

            return event;
        }

        wait_queue_sleep(&window->writers);
    }
}

void app_window_send(uint32_t id, const window_event_t* event)
{
    uint32_t flags = cpu_irq_save();
    window_event_t* slot = app_window_room(id);

    if (slot != 0)
    {
        *slot = *event;
    }

    cpu_irq_restore(flags);
}

void app_window_print(uint32_t id, const char* text, uint32_t length)
{
    uint32_t flags = cpu_irq_save();
    app_window_t* window = app_window_find(id);

    /* Programs print a character at a time: add to the last event. */
    if (window != 0 && window->event_head != window->event_tail)
    {
        uint32_t last = (window->event_head + APP_WINDOW_EVENTS - 1) % APP_WINDOW_EVENTS;
        window_event_t* event = &window->events[last];

        if (event->kind == WINDOW_EVENT_PRINT && event->length + length <= sizeof(event->text))
        {
            memcpy(&event->text[event->length], text, length);
            event->length = (uint16_t)(event->length + length);
            length = 0;
        }
    }

    if (length != 0)
    {
        window_event_t* event = app_window_room(id);

        if (event != 0)
        {
            event->kind = WINDOW_EVENT_PRINT;
            event->length = (uint16_t)length;
            memcpy(event->text, text, length);
        }
    }

    cpu_irq_restore(flags);
}

uint32_t app_window_wait_key(uint32_t id, uint64_t wake_tick)
{
    uint32_t key = 0;
    uint32_t flags = cpu_irq_save();

    for (;;)
    {
        app_window_t* window = app_window_find(id);

        if (window == 0 || window->closed)
        {
            break;
        }

        if (window->key_head != window->key_tail)
        {
            key = window->keys[window->key_tail];
            window->key_tail = (window->key_tail + 1) % APP_WINDOW_KEYS;
            break;
        }

        if (timer_ticks() >= wake_tick)
        {
            break;
        }

        wait_queue_sleep_until(&window->readers, wake_tick);
    }

    cpu_irq_restore(flags);

    return key;
}

int app_window_read(uint32_t owner, int id, window_event_t* event)
{
    int result = 0;
    uint32_t flags = cpu_irq_save();
    app_window_t* window = app_window_owned(owner, id);

    if (window == 0)
    {
        result = SYSCALL_WINDOW_ENDED;
    }
    else if (window->event_head != window->event_tail)
    {
        *event = window->events[window->event_tail];
        window->event_tail = (window->event_tail + 1) % APP_WINDOW_EVENTS;
        wait_queue_wake_all(&window->writers);
        result = 1;
    }
    else if (window->program == 0 || window->program->live_threads == 0)
    {
        if (window->program != 0)
        {
            process_wait(window->program, 0);
        }

        app_window_free(window);
        result = SYSCALL_WINDOW_ENDED;
    }

    cpu_irq_restore(flags);

    return result;
}

int app_window_key(uint32_t owner, int id, uint32_t key)
{
    uint32_t flags = cpu_irq_save();
    app_window_t* window = app_window_owned(owner, id);
    int sent = 0;

    if (window != 0 && !window->closed)
    {
        uint32_t next = (window->key_head + 1) % APP_WINDOW_KEYS;

        if (next != window->key_tail)
        {
            window->keys[window->key_head] = key;
            window->key_head = next;
            wait_queue_wake_all(&window->readers);
            sent = 1;
        }
    }

    cpu_irq_restore(flags);

    return sent;
}

int app_window_close(uint32_t owner, int id)
{
    uint32_t flags = cpu_irq_save();
    app_window_t* window = app_window_owned(owner, id);

    if (window != 0)
    {
        app_window_shut(window);
    }

    cpu_irq_restore(flags);

    return window != 0;
}

void app_window_owner_gone(uint32_t owner)
{
    uint32_t flags = cpu_irq_save();

    for (uint32_t i = 0; i < APP_WINDOW_MAX; ++i)
    {
        if (app_windows[i].id != 0 && app_windows[i].owner == owner)
        {
            app_window_shut(&app_windows[i]);
        }
    }

    app_window_sweep();

    cpu_irq_restore(flags);
}
