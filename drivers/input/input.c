#include "input.h"

#include "cpu/cpu.h"
#include "string.h"
#include "time/timer.h"

#define INPUT_MAX_DEVICES 4

static const input_device_t* input_devices[INPUT_MAX_DEVICES];
static uint32_t input_device_count;

void input_queue_push(input_queue_t* queue, const void* event)
{
    uint32_t flags = cpu_irq_save();
    uint32_t next_head = (queue->head + 1) % queue->capacity;

    if (next_head != queue->tail)
    {
        memcpy(queue->events + queue->head * queue->event_size, event, queue->event_size);
        queue->head = next_head;

        /* All of them, so a reader killed just now can't eat the wake. */
        wait_queue_wake_all(&queue->readers);
    }

    cpu_irq_restore(flags);
}

/* Interrupts must be off. */
static void input_queue_take(input_queue_t* queue, void* event)
{
    memcpy(event, queue->events + queue->tail * queue->event_size, queue->event_size);
    queue->tail = (queue->tail + 1) % queue->capacity;
}

void input_queue_read(input_queue_t* queue, void* event)
{
    uint32_t flags = cpu_irq_save();

    while (queue->head == queue->tail)
    {
        wait_queue_sleep(&queue->readers);
    }

    input_queue_take(queue, event);
    cpu_irq_restore(flags);
}

int input_queue_read_until(input_queue_t* queue, void* event, uint64_t wake_tick)
{
    uint32_t flags = cpu_irq_save();
    int found = 1;

    while (queue->head == queue->tail && found)
    {
        if (timer_ticks() >= wake_tick)
        {
            found = 0;
        }
        else
        {
            wait_queue_sleep_until(&queue->readers, wake_tick);
        }
    }

    if (found)
    {
        input_queue_take(queue, event);
    }

    cpu_irq_restore(flags);

    return found;
}

int input_queue_pending(input_queue_t* queue)
{
    uint32_t flags = cpu_irq_save();
    int pending = queue->head != queue->tail;
    cpu_irq_restore(flags);

    return pending;
}

void input_queue_flush(input_queue_t* queue)
{
    uint32_t flags = cpu_irq_save();
    queue->tail = queue->head;
    cpu_irq_restore(flags);
}

void input_register(const input_device_t* device)
{
    if (input_device_count < INPUT_MAX_DEVICES)
    {
        input_devices[input_device_count++] = device;
    }
}

const input_device_t* input_get_device(uint32_t index)
{
    return index < input_device_count ? input_devices[index] : 0;
}
