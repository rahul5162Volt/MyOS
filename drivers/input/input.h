#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

#include "sync/sync.h"

/*
 * What input devices share: a queue of events that readers sleep on,
 * and a list of the devices found. Each driver has its own event type
 * and gives the queue its storage.
 */

typedef struct
{
    uint8_t* events; /* capacity * event_size bytes */
    uint32_t event_size;
    uint32_t capacity; /* one slot stays free */
    uint32_t head;     /* shared with the interrupt */
    uint32_t tail;
    wait_queue_t readers;
} input_queue_t;

#define INPUT_QUEUE(storage)                                               \
    {                                                                      \
        .events = (uint8_t*)(storage), .event_size = sizeof((storage)[0]), \
        .capacity = sizeof(storage) / sizeof((storage)[0])                 \
    }

/* Safe in interrupt handlers. A full queue loses the new event. */
void input_queue_push(input_queue_t* queue, const void* event);

/* Sleeps until there is an event. */
void input_queue_read(input_queue_t* queue, void* event);

/* Same, but gives up at timer tick `wake_tick` and returns 0. */
int input_queue_read_until(input_queue_t* queue, void* event, uint64_t wake_tick);

int input_queue_pending(input_queue_t* queue);

void input_queue_flush(input_queue_t* queue);

typedef struct
{
    const char* name;
    input_queue_t* queue;
} input_device_t;

/* Called by a driver whose device is there. `device` must stay valid. */
void input_register(const input_device_t* device);

/* The registered devices; 0 past the last one. */
const input_device_t* input_get_device(uint32_t index);

#endif
