#include "xhci.h"

#include "kprintf.h"
#include "lib/string.h"
#include "memory.h"
#include "paging.h"
#include "pci.h"
#include "sched/thread.h"
#include "time/timer.h"
#include "usb.h"
#include "usb_hid.h"
#include "mouse.h"
#include "keyboard.h"
#include "vm_layout.h"

/* PCI. */
#define XHCI_PCI_CLASS       0x0C
#define XHCI_PCI_SUBCLASS    0x03
#define XHCI_PCI_PROG_IF     0x30
#define PCI_REGISTER_COMMAND 0x04
#define PCI_REGISTER_BAR0    0x10
#define PCI_REGISTER_BAR1    0x14
#define PCI_COMMAND_MEMORY   0x0002
#define PCI_COMMAND_MASTER   0x0004
#define PCI_BAR_64BIT        0x4

#define XHCI_MAX_MAP 0x100000u

/* Capability registers, as indexes of 32-bit words. */
#define CAP_LENGTH     0
#define CAP_HCSPARAMS1 1
#define CAP_HCSPARAMS2 2
#define CAP_HCCPARAMS1 4
#define CAP_DBOFF      5
#define CAP_RTSOFF     6

#define HCC_CONTEXT_64 0x4

/* Operational registers. */
#define OP_USBCMD   0
#define OP_USBSTS   1
#define OP_PAGESIZE 2
#define OP_CRCR     6
#define OP_DCBAAP   12
#define OP_CONFIG   14
#define OP_PORTS    (0x400 / 4) /* PORTSC, four words per port */

#define USBCMD_RUN   (1u << 0)
#define USBCMD_RESET (1u << 1)
#define USBSTS_HALT  (1u << 0)
#define USBSTS_CNR   (1u << 11) /* controller not ready */

#define PORTSC_CONNECT       (1u << 0)
#define PORTSC_ENABLED       (1u << 1) /* writing 1 disables */
#define PORTSC_RESET         (1u << 4)
#define PORTSC_POWER         (1u << 9)
#define PORTSC_KEEP          (PORTSC_POWER | 0x0000C000u | 0x0E000000u) /* safe to write back */
#define PORTSC_CSC           (1u << 17)
#define PORTSC_CHANGES       0x00FE0000u /* write 1 to clear */
#define PORTSC_SPEED(portsc) (((portsc) >> 10) & 0xF)

/* Interrupter 0 in the runtime registers. */
#define RT_ERSTSZ (0x28 / 4)
#define RT_ERSTBA (0x30 / 4)
#define RT_ERDP   (0x38 / 4)
#define ERDP_BUSY (1u << 3)

/* USB legacy support, an extended capability. */
#define XECP_LEGACY       1
#define LEGACY_BIOS_OWNED (1u << 16)
#define LEGACY_OS_OWNED   (1u << 24)
#define LEGACY_SMI_ENABLE 0x0000E011u
#define LEGACY_SMI_EVENTS 0xE0000000u

/* Transfer request blocks. */
#define TRB_NORMAL            1
#define TRB_SETUP             2
#define TRB_DATA              3
#define TRB_STATUS            4
#define TRB_LINK              6
#define TRB_ENABLE_SLOT       9
#define TRB_DISABLE_SLOT      10
#define TRB_ADDRESS_DEVICE    11
#define TRB_CONFIGURE         12
#define TRB_EVALUATE          13
#define TRB_RESET_ENDPOINT    14
#define TRB_SET_DEQUEUE       16
#define TRB_TRANSFER_EVENT    32
#define TRB_COMMAND_DONE      33
#define TRB_PORT_CHANGE       34
#define TRB_CYCLE             (1u << 0)
#define TRB_TOGGLE_CYCLE      (1u << 1)
#define TRB_SHORT_OK          (1u << 2)
#define TRB_INTERRUPT         (1u << 5)
#define TRB_IMMEDIATE         (1u << 6)
#define TRB_DATA_IN           (1u << 16)
#define TRB_TYPE(type)        ((uint32_t)(type) << 10)
#define TRB_TYPE_OF(control)  (((control) >> 10) & 0x3F)
#define TRB_SLOT(control)     ((control) >> 24)
#define TRB_ENDPOINT(control) (((control) >> 16) & 0x1F)

#define COMPLETION_SUCCESS      1
#define COMPLETION_STALL        6
#define COMPLETION_SHORT_PACKET 13

/* Requests to a device. */
#define REQUEST_GET_DESCRIPTOR    6
#define REQUEST_SET_CONFIGURATION 9
#define REQUEST_SET_IDLE          10
#define REQUEST_SET_PROTOCOL      11
#define DESCRIPTOR_DEVICE         1
#define DESCRIPTOR_CONFIG         2
#define TO_HID_INTERFACE          0x21
#define DEVICE_TO_HOST            0x80

#define RING_TRBS          (MEMORY_PAGE_SIZE / 16)
#define XHCI_MAX_SLOTS     16
#define XHCI_MAX_PORTS     64
#define XHCI_CONTROLLERS   2
#define XHCI_DEVICES       8
#define XHCI_DEVICE_HIDS   2
#define XHCI_TIMEOUT_TICKS TIMER_HZ
#define XHCI_ERROR_LIMIT   8

typedef struct
{
    uint32_t parameter;
    uint32_t parameter_high;
    uint32_t status;
    uint32_t control;
} trb_t;

/* A ring the driver fills; its last entry leads back to the first. */
typedef struct
{
    trb_t* trbs;
    uint32_t physical;
    uint32_t next;
    uint32_t cycle;
} ring_t;

typedef struct
{
    usb_hid_interface_t interface;
    uint8_t dci; /* the endpoint's number in the controller's contexts */
    ring_t ring;
    uint32_t report_physical;
    uint32_t errors;
    usb_keyboard_t keyboard;
} hid_t;

typedef struct
{
    uint8_t port; /* from 1; 0 marks a free entry */
    uint8_t slot;
    uint8_t speed;
    uint8_t hid_count;
    uint32_t input_physical;
    uint32_t output_physical;
    uint32_t buffer_physical; /* for control transfers */
    ring_t control;
    hid_t hids[XHCI_DEVICE_HIDS];
} device_t;

typedef struct
{
    volatile uint32_t* operational;
    volatile uint32_t* runtime;
    volatile uint32_t* doorbells;
    uint32_t context_size;
    uint32_t ports;
    uint32_t* dcbaa; /* one 64-bit address per slot */
    ring_t command;
    trb_t* events;
    uint32_t events_physical;
    uint32_t event_next;
    uint32_t event_cycle;
    uint64_t changed_ports; /* to look at again */
    int dead;               /* stopped answering */
    device_t devices[XHCI_DEVICES];
} xhci_t;

static xhci_t controllers[XHCI_CONTROLLERS];
static uint32_t controller_count;

static int keyboard_registered;
static int mouse_registered;
static int key_seen;
static int motion_seen;

uint32_t xhci_endpoint_interval(uint32_t speed, uint8_t interval)
{
    uint32_t exponent = 0;

    if (speed == XHCI_SPEED_HIGH || speed >= XHCI_SPEED_SUPER)
    {
        /* Already an exponent, counted from 1. */
        exponent = interval > 0 ? interval - 1u : 0;
        return exponent > 15 ? 15 : exponent;
    }

    /* Milliseconds: the largest power of two of 125 us within it. */
    for (uint32_t periods = (interval ? interval : 1u) * 8; periods > 1; periods >>= 1)
    {
        ++exponent;
    }

    return exponent > 10 ? 10 : exponent;
}

/* A zeroed page the controller can be given, or 0. */
static uint32_t allocate_page(void)
{
    uint32_t page =
        (uint32_t)(uintptr_t)memory_allocate_page_below(KERNEL_DIRECT_MAP_PHYSICAL_LIMIT);

    if (page != 0)
    {
        memset(PHYS_TO_VIRT(page), 0, MEMORY_PAGE_SIZE);
    }

    return page;
}

static void free_page(uint32_t page)
{
    if (page != 0)
    {
        memory_free_page((void*)(uintptr_t)page);
    }
}

static int ring_create(ring_t* ring)
{
    ring->physical = allocate_page();
    ring->trbs = PHYS_TO_VIRT(ring->physical);
    ring->next = 0;
    ring->cycle = TRB_CYCLE;

    return ring->physical != 0;
}

/* Returns the entry's physical address, which its event names. */
static uint32_t ring_push(ring_t* ring, uint32_t parameter, uint32_t parameter_high,
                          uint32_t status, uint32_t control)
{
    trb_t* trb = &ring->trbs[ring->next];
    uint32_t address = ring->physical + ring->next * sizeof(trb_t);

    trb->parameter = parameter;
    trb->parameter_high = parameter_high;
    trb->status = status;

    /* The cycle bit hands the entry over, so it goes last. */
    __asm__ volatile("" : : : "memory");
    trb->control = control | ring->cycle;

    if (++ring->next == RING_TRBS - 1)
    {
        trb = &ring->trbs[ring->next];
        trb->parameter = ring->physical;
        __asm__ volatile("" : : : "memory");
        trb->control = TRB_TYPE(TRB_LINK) | TRB_TOGGLE_CYCLE | ring->cycle;
        ring->next = 0;
        ring->cycle ^= TRB_CYCLE;
    }

    return address;
}

static void write64(volatile uint32_t* reg, uint32_t value)
{
    reg[0] = value;
    reg[1] = 0;
}

static int wait_register(const volatile uint32_t* reg, uint32_t mask, uint32_t value)
{
    uint64_t end = timer_ticks() + XHCI_TIMEOUT_TICKS;

    while ((*reg & mask) != value)
    {
        if (timer_ticks() > end)
        {
            return 0;
        }

        thread_yield();
    }

    return 1;
}

/* Takes the next event, if the controller has written one. */
static int next_event(xhci_t* xhci, trb_t* event)
{
    const volatile trb_t* trb = &xhci->events[xhci->event_next];

    if ((trb->control & TRB_CYCLE) != xhci->event_cycle)
    {
        return 0;
    }

    __asm__ volatile("" : : : "memory");
    *event = *(const trb_t*)trb;

    if (++xhci->event_next == RING_TRBS)
    {
        xhci->event_next = 0;
        xhci->event_cycle ^= TRB_CYCLE;
    }

    write64(&xhci->runtime[RT_ERDP],
            (xhci->events_physical + xhci->event_next * sizeof(trb_t)) | ERDP_BUSY);

    return 1;
}

static void queue_report(xhci_t* xhci, const device_t* device, hid_t* hid)
{
    ring_push(&hid->ring, hid->report_physical, 0, hid->interface.max_packet,
              TRB_TYPE(TRB_NORMAL) | TRB_INTERRUPT | TRB_SHORT_OK);
    xhci->doorbells[device->slot] = hid->dci;
}

static void handle_report(xhci_t* xhci, device_t* device, hid_t* hid, const trb_t* event)
{
    uint32_t code = event->status >> 24;

    if (code != COMPLETION_SUCCESS && code != COMPLETION_SHORT_PACKET)
    {
        /* The endpoint halts. Give up on it: unplugging starts over. */
        if (++hid->errors <= XHCI_ERROR_LIMIT)
        {
            kprintf("USB: port %u transfer failed (code %u)\n", device->port, (unsigned)code);
        }

        return;
    }

    uint32_t length = hid->interface.max_packet - (event->status & 0xFFFFFF);
    const uint8_t* report = PHYS_TO_VIRT(hid->report_physical);

    if (hid->interface.protocol == USB_HID_KEYBOARD)
    {
        if (!key_seen && length >= USB_HID_KEYBOARD_REPORT && report[2] != 0)
        {
            key_seen = 1;
            kprintf("USB keyboard: first key\n");
        }

        usb_keyboard_report(&hid->keyboard, report, length, timer_ticks());
    }
    else
    {
        if (!motion_seen)
        {
            motion_seen = 1;
            kprintf("USB mouse: first report\n");
        }

        usb_mouse_report(report, length);
    }

    queue_report(xhci, device, hid);
}

/* Acts on an event nobody is waiting for. */
static void handle_event(xhci_t* xhci, const trb_t* event)
{
    uint32_t type = TRB_TYPE_OF(event->control);

    if (type == TRB_PORT_CHANGE)
    {
        uint32_t port = event->parameter >> 24;

        if (port >= 1 && port <= xhci->ports)
        {
            xhci->changed_ports |= 1ull << (port - 1);
        }
    }
    else if (type == TRB_TRANSFER_EVENT)
    {
        for (uint32_t i = 0; i < XHCI_DEVICES; ++i)
        {
            device_t* device = &xhci->devices[i];

            if (device->port == 0 || device->slot != TRB_SLOT(event->control))
            {
                continue;
            }

            for (uint32_t h = 0; h < device->hid_count; ++h)
            {
                if (device->hids[h].dci == TRB_ENDPOINT(event->control))
                {
                    handle_report(xhci, device, &device->hids[h], event);
                }
            }
        }
    }
}

/*
 * Waits for the event of `type` that names `address`, handling others.
 * Returns its completion code, or 0 if none came.
 */
static uint32_t wait_event(xhci_t* xhci, uint32_t type, uint32_t address, trb_t* event)
{
    uint64_t end = timer_ticks() + XHCI_TIMEOUT_TICKS;

    while (timer_ticks() <= end)
    {
        if (!next_event(xhci, event))
        {
            thread_yield();
        }
        else if (TRB_TYPE_OF(event->control) == type && event->parameter == address)
        {
            return event->status >> 24;
        }
        else
        {
            handle_event(xhci, event);
        }
    }

    return 0;
}

/* Returns the completion code; `slot` gets the event's slot number. */
static uint32_t run_command(xhci_t* xhci, uint32_t parameter, uint32_t control, uint32_t* slot)
{
    trb_t event = {0};
    uint32_t address = ring_push(&xhci->command, parameter, 0, 0, control);

    xhci->doorbells[0] = 0;

    uint32_t code = wait_event(xhci, TRB_COMMAND_DONE, address, &event);

    if (slot != 0)
    {
        *slot = TRB_SLOT(event.control);
    }

    if (code == 0)
    {
        xhci->dead = 1;
        kprintf("USB: the controller stopped answering\n");
    }

    return code;
}

static uint32_t command_for(uint32_t type, uint32_t slot, uint32_t endpoint)
{
    return TRB_TYPE(type) | (endpoint << 16) | (slot << 24);
}

/* A halted endpoint must be reset and told where to go on. */
static void recover_endpoint(xhci_t* xhci, const device_t* device, ring_t* ring, uint32_t dci)
{
    run_command(xhci, 0, command_for(TRB_RESET_ENDPOINT, device->slot, dci), 0);
    run_command(xhci, (ring->physical + ring->next * sizeof(trb_t)) | ring->cycle,
                command_for(TRB_SET_DEQUEUE, device->slot, dci), 0);
}

/*
 * A request on the default endpoint; data goes through the device's
 * buffer. Returns 1 if the device took it.
 */
static int control_transfer(xhci_t* xhci, device_t* device, uint8_t request_type, uint8_t request,
                            uint16_t value, uint16_t index, uint16_t length)
{
    ring_t* ring = &device->control;
    int in = (request_type & DEVICE_TO_HOST) != 0;
    uint32_t transfer_type = length == 0 ? 0 : (in ? 3u : 2u);
    trb_t event;

    ring_push(ring, request_type | (request << 8) | ((uint32_t)value << 16),
              index | ((uint32_t)length << 16), 8,
              TRB_TYPE(TRB_SETUP) | TRB_IMMEDIATE | (transfer_type << 16));

    if (length != 0)
    {
        ring_push(ring, device->buffer_physical, 0, length,
                  TRB_TYPE(TRB_DATA) | (in ? TRB_DATA_IN : 0));
    }

    /* The status stage goes the other way. */
    uint32_t status =
        ring_push(ring, 0, 0, 0,
                  TRB_TYPE(TRB_STATUS) | TRB_INTERRUPT | (length != 0 && in ? 0 : TRB_DATA_IN));

    xhci->doorbells[device->slot] = 1;

    uint64_t end = timer_ticks() + XHCI_TIMEOUT_TICKS;

    while (timer_ticks() <= end)
    {
        if (!next_event(xhci, &event))
        {
            thread_yield();
            continue;
        }

        if (TRB_TYPE_OF(event.control) != TRB_TRANSFER_EVENT ||
            TRB_SLOT(event.control) != device->slot || TRB_ENDPOINT(event.control) != 1)
        {
            handle_event(xhci, &event);
            continue;
        }

        uint32_t code = event.status >> 24;

        /* A short data stage still has its status stage to come. */
        if (event.parameter == status && code == COMPLETION_SUCCESS)
        {
            return 1;
        }

        if (code != COMPLETION_SUCCESS && code != COMPLETION_SHORT_PACKET)
        {
            recover_endpoint(xhci, device, ring, 1);
            return 0;
        }
    }

    return 0;
}

static int get_descriptor(xhci_t* xhci, device_t* device, uint8_t type, uint16_t length)
{
    return control_transfer(xhci, device, DEVICE_TO_HOST, REQUEST_GET_DESCRIPTOR,
                            (uint16_t)(type << 8), 0, length);
}

/* Context 0 is the input control one, 1 the slot, then the endpoints. */
static uint32_t* input_context(const xhci_t* xhci, const device_t* device, uint32_t index)
{
    return (uint32_t*)((uint8_t*)PHYS_TO_VIRT(device->input_physical) + index * xhci->context_size);
}

static void set_endpoint(uint32_t* context, uint32_t type, uint32_t max_packet, const ring_t* ring,
                         uint32_t interval, uint32_t average)
{
    context[0] = interval << 16;
    context[1] = (3u << 1) | (type << 3) | (max_packet << 16); /* 3 retries */
    context[2] = ring->physical | ring->cycle;
    context[3] = 0;
    context[4] = average | (type == 7 ? max_packet << 16 : 0);
}

static int address_device(xhci_t* xhci, device_t* device)
{
    uint32_t max_packet = device->speed >= XHCI_SPEED_SUPER  ? 512
                          : device->speed == XHCI_SPEED_HIGH ? 64
                                                             : 8;

    input_context(xhci, device, 0)[1] = 0x3; /* the slot and endpoint 0 */
    input_context(xhci, device, 1)[0] = (1u << 27) | ((uint32_t)device->speed << 20);
    input_context(xhci, device, 1)[1] = (uint32_t)device->port << 16;
    set_endpoint(input_context(xhci, device, 2), 4, max_packet, &device->control, 0, 8);

    xhci->dcbaa[device->slot * 2] = device->output_physical;

    if (run_command(xhci, device->input_physical, command_for(TRB_ADDRESS_DEVICE, device->slot, 0),
                    0) != COMPLETION_SUCCESS ||
        !get_descriptor(xhci, device, DESCRIPTOR_DEVICE, 8))
    {
        return 0;
    }

    /* A full-speed device says how big its packets on endpoint 0 are. */
    uint8_t real = ((const uint8_t*)PHYS_TO_VIRT(device->buffer_physical))[7];

    if (device->speed != XHCI_SPEED_FULL || real == max_packet || real < 8)
    {
        return 1;
    }

    input_context(xhci, device, 0)[1] = 0x2;
    input_context(xhci, device, 2)[1] = (3u << 1) | (4u << 3) | ((uint32_t)real << 16);

    return run_command(xhci, device->input_physical, command_for(TRB_EVALUATE, device->slot, 0),
                       0) == COMPLETION_SUCCESS;
}

/* Reads the device's configuration and starts its keyboard and mouse. */
static int configure_device(xhci_t* xhci, device_t* device)
{
    const uint8_t* buffer = PHYS_TO_VIRT(device->buffer_physical);
    usb_hid_interface_t found[XHCI_DEVICE_HIDS];

    if (!get_descriptor(xhci, device, DESCRIPTOR_CONFIG, 9))
    {
        return 0;
    }

    uint32_t length = buffer[2] | ((uint32_t)buffer[3] << 8);

    length = length > MEMORY_PAGE_SIZE ? MEMORY_PAGE_SIZE : length;

    if (!get_descriptor(xhci, device, DESCRIPTOR_CONFIG, (uint16_t)length))
    {
        return 0;
    }

    uint8_t configuration = buffer[5];
    uint32_t count = usb_find_hid_interfaces(buffer, length, found, XHCI_DEVICE_HIDS);

    if (count == 0)
    {
        return 0;
    }

    uint32_t add = 1; /* the slot */
    uint32_t last = 1;

    for (uint32_t i = 0; i < count; ++i)
    {
        hid_t* hid = &device->hids[i];

        hid->interface = found[i];
        hid->dci = (uint8_t)((found[i].endpoint & 0xF) * 2 + 1);
        hid->report_physical = allocate_page();
        device->hid_count = (uint8_t)(i + 1); /* so that it is freed */

        if (!ring_create(&hid->ring) || hid->report_physical == 0)
        {
            return 0;
        }

        set_endpoint(input_context(xhci, device, hid->dci + 1u), 7, found[i].max_packet, &hid->ring,
                     xhci_endpoint_interval(device->speed, found[i].interval), found[i].max_packet);
        add |= 1u << hid->dci;
        last = hid->dci > last ? hid->dci : last;
    }

    input_context(xhci, device, 0)[1] = add;
    input_context(xhci, device, 1)[0] = (last << 27) | ((uint32_t)device->speed << 20);

    if (run_command(xhci, device->input_physical, command_for(TRB_CONFIGURE, device->slot, 0), 0) !=
            COMPLETION_SUCCESS ||
        !control_transfer(xhci, device, 0, REQUEST_SET_CONFIGURATION, configuration, 0, 0))
    {
        return 0;
    }

    for (uint32_t i = 0; i < count; ++i)
    {
        hid_t* hid = &device->hids[i];
        int is_keyboard = hid->interface.protocol == USB_HID_KEYBOARD;

        /* The boot reports; and only send one when something changes. */
        control_transfer(xhci, device, TO_HID_INTERFACE, REQUEST_SET_PROTOCOL, 0,
                         hid->interface.interface, 0);
        control_transfer(xhci, device, TO_HID_INTERFACE, REQUEST_SET_IDLE, 0,
                         hid->interface.interface, 0);
        queue_report(xhci, device, hid);

        if (is_keyboard && !keyboard_registered)
        {
            keyboard_registered = 1;
            keyboard_register_usb();
        }
        else if (!is_keyboard && !mouse_registered)
        {
            mouse_registered = 1;
            mouse_register_usb();
        }

        kprintf("USB %s ready (port %u)\n", is_keyboard ? "keyboard" : "mouse", device->port);
    }

    return 1;
}

static void remove_device(xhci_t* xhci, device_t* device)
{
    for (uint32_t i = 0; i < device->hid_count; ++i)
    {
        hid_t* hid = &device->hids[i];

        if (hid->interface.protocol == USB_HID_KEYBOARD)
        {
            usb_keyboard_release(&hid->keyboard);
        }
    }

    /* The controller must let go of the memory before it is freed. */
    if (run_command(xhci, 0, command_for(TRB_DISABLE_SLOT, device->slot, 0), 0) ==
        COMPLETION_SUCCESS)
    {
        xhci->dcbaa[device->slot * 2] = 0;

        for (uint32_t i = 0; i < device->hid_count; ++i)
        {
            free_page(device->hids[i].ring.physical);
            free_page(device->hids[i].report_physical);
        }

        free_page(device->control.physical);
        free_page(device->input_physical);
        free_page(device->output_physical);
        free_page(device->buffer_physical);
    }

    memset(device, 0, sizeof(*device));
}

static void add_device(xhci_t* xhci, uint8_t port, uint8_t speed)
{
    device_t* device = 0;

    for (uint32_t i = 0; i < XHCI_DEVICES && device == 0; ++i)
    {
        device = xhci->devices[i].port == 0 ? &xhci->devices[i] : 0;
    }

    uint32_t slot = 0;

    if (device == 0 ||
        run_command(xhci, 0, command_for(TRB_ENABLE_SLOT, 0, 0), &slot) != COMPLETION_SUCCESS)
    {
        return;
    }

    if (slot == 0 || slot > XHCI_MAX_SLOTS)
    {
        return;
    }

    device->port = port;
    device->slot = (uint8_t)slot;
    device->speed = speed;
    device->input_physical = allocate_page();
    device->output_physical = allocate_page();
    device->buffer_physical = allocate_page();

    if (!ring_create(&device->control) || device->input_physical == 0 ||
        device->output_physical == 0 || device->buffer_physical == 0 ||
        !address_device(xhci, device) || !configure_device(xhci, device))
    {
        /* A hub, a stick, or a device that failed: leave it alone. */
        kprintf("USB: port %u has no keyboard or mouse\n", port);
        remove_device(xhci, device);
    }
}

/* Brings a port in line with what is plugged into it. */
static void update_port(xhci_t* xhci, uint32_t index, int at_boot)
{
    volatile uint32_t* portsc = &xhci->operational[OP_PORTS + index * 4];
    uint32_t value = *portsc;
    device_t* device = 0;

    for (uint32_t i = 0; i < XHCI_DEVICES; ++i)
    {
        if (xhci->devices[i].port == index + 1)
        {
            device = &xhci->devices[i];
        }
    }

    *portsc = (value & PORTSC_KEEP) | (value & PORTSC_CHANGES);

    if (device != 0 && (!(value & PORTSC_CONNECT) || (value & PORTSC_CSC)))
    {
        kprintf("USB: device on port %u removed\n", (unsigned)(index + 1));
        remove_device(xhci, device);
        device = 0;
    }

    /* Only a new plug: a device we left alone stays that way. */
    if (device != 0 || !(value & PORTSC_CONNECT) || !(at_boot || (value & PORTSC_CSC)))
    {
        return;
    }

    /* A USB 3 port enables itself; a USB 2 port needs a reset. */
    if (!(value & PORTSC_ENABLED))
    {
        timer_sleep_ms(100); /* let the plug settle */
        *portsc = (*portsc & PORTSC_KEEP) | PORTSC_RESET;

        if (!wait_register(portsc, PORTSC_RESET | PORTSC_ENABLED, PORTSC_ENABLED))
        {
            return;
        }

        timer_sleep_ms(10); /* recovery time */
    }

    value = *portsc;
    *portsc = (value & PORTSC_KEEP) | (value & PORTSC_CHANGES);
    add_device(xhci, (uint8_t)(index + 1), PORTSC_SPEED(value));
}

static void poll_controller(xhci_t* xhci)
{
    trb_t event;

    while (next_event(xhci, &event))
    {
        handle_event(xhci, &event);
    }

    for (uint32_t i = 0; i < xhci->ports && xhci->changed_ports != 0 && !xhci->dead; ++i)
    {
        if (xhci->changed_ports & (1ull << i))
        {
            xhci->changed_ports &= ~(1ull << i);
            update_port(xhci, i, 0);
        }
    }

    for (uint32_t i = 0; i < XHCI_DEVICES; ++i)
    {
        for (uint32_t h = 0; h < xhci->devices[i].hid_count; ++h)
        {
            usb_keyboard_repeat(&xhci->devices[i].hids[h].keyboard, timer_ticks());
        }
    }
}

static void poll_thread(void* argument)
{
    (void)argument;

    for (;;)
    {
        for (uint32_t i = 0; i < controller_count; ++i)
        {
            if (!controllers[i].dead)
            {
                poll_controller(&controllers[i]);
            }
        }

        thread_sleep_until(timer_ticks() + 1);
    }
}

/* Asks the firmware, which may be faking PS/2 with it, to let go. */
static void take_over(volatile uint32_t* capability, uint32_t size)
{
    uint32_t offset = capability[CAP_HCCPARAMS1] >> 16;

    for (uint32_t i = 0; i < 64 && offset != 0 && (offset + 2) * 4 <= size; ++i)
    {
        uint32_t header = capability[offset];

        if ((header & 0xFF) == XECP_LEGACY)
        {
            capability[offset] = header | LEGACY_OS_OWNED;

            if (!wait_register(&capability[offset], LEGACY_BIOS_OWNED, 0))
            {
                kprintf("USB: the firmware did not let go; taking over anyway\n");
            }

            /* And no more interrupts into the firmware. */
            capability[offset + 1] =
                (capability[offset + 1] & ~LEGACY_SMI_ENABLE) | LEGACY_SMI_EVENTS;
            return;
        }

        uint32_t next = (header >> 8) & 0xFF;

        offset = next != 0 ? offset + next : 0;
    }
}

static int allocate_structures(xhci_t* xhci, uint32_t scratchpads)
{
    uint32_t dcbaa = allocate_page();
    uint32_t segments = allocate_page();

    xhci->events_physical = allocate_page();

    if (dcbaa == 0 || segments == 0 || xhci->events_physical == 0 || !ring_create(&xhci->command))
    {
        return 0;
    }

    xhci->dcbaa = PHYS_TO_VIRT(dcbaa);
    xhci->events = PHYS_TO_VIRT(xhci->events_physical);
    xhci->event_cycle = TRB_CYCLE;

    /* Memory the controller asks for, listed through the first slot. */
    if (scratchpads != 0)
    {
        uint32_t list = allocate_page();
        uint32_t* entries = PHYS_TO_VIRT(list);

        if (list == 0 || scratchpads > MEMORY_PAGE_SIZE / 8)
        {
            return 0;
        }

        for (uint32_t i = 0; i < scratchpads; ++i)
        {
            entries[i * 2] = allocate_page();

            if (entries[i * 2] == 0)
            {
                return 0;
            }
        }

        xhci->dcbaa[0] = list;
    }

    /* The event ring is one segment. */
    uint32_t* segment = PHYS_TO_VIRT(segments);

    segment[0] = xhci->events_physical;
    segment[2] = RING_TRBS;

    write64(&xhci->operational[OP_DCBAAP], dcbaa);
    write64(&xhci->operational[OP_CRCR], xhci->command.physical | TRB_CYCLE);
    xhci->runtime[RT_ERSTSZ] = 1;
    write64(&xhci->runtime[RT_ERDP], xhci->events_physical);
    write64(&xhci->runtime[RT_ERSTBA], segments);

    return 1;
}

/* Maps the registers; returns 0 if they can't be reached. */
static volatile uint32_t* map_registers(const pci_device_t* pci, uint32_t* size)
{
    uint8_t bus = pci->bus;
    uint8_t slot = pci->device;
    uint8_t function = pci->function;
    uint32_t low = pci_config_read32(bus, slot, function, PCI_REGISTER_BAR0);
    uint32_t high =
        (low & PCI_BAR_64BIT) ? pci_config_read32(bus, slot, function, PCI_REGISTER_BAR1) : 0;
    uint64_t address = ((uint64_t)high << 32) | (low & ~0xFu);

    if ((low & 1) || address == 0)
    {
        return 0;
    }

    /* The status half is write-one-to-clear: write zeros there. */
    uint32_t command = pci_config_read32(bus, slot, function, PCI_REGISTER_COMMAND) & 0xFFFF;

    /* The size: the address bits that stay zero, with decoding off. */
    pci_config_write32(bus, slot, function, PCI_REGISTER_COMMAND, command & ~PCI_COMMAND_MEMORY);
    pci_config_write32(bus, slot, function, PCI_REGISTER_BAR0, 0xFFFFFFFF);

    uint32_t mask = pci_config_read32(bus, slot, function, PCI_REGISTER_BAR0) & ~0xFu;

    pci_config_write32(bus, slot, function, PCI_REGISTER_BAR0, low);
    pci_config_write32(bus, slot, function, PCI_REGISTER_COMMAND,
                       command | PCI_COMMAND_MEMORY | PCI_COMMAND_MASTER);

    *size = ~mask + 1;

    if (*size < MEMORY_PAGE_SIZE || *size > XHCI_MAX_MAP)
    {
        *size = *size > XHCI_MAX_MAP ? XHCI_MAX_MAP : MEMORY_PAGE_SIZE;
    }

    volatile uint32_t* registers =
        paging_map_device_above_4g(address, *size, PAGE_WRITABLE | PAGE_CACHE_DISABLE);

    if (registers == 0)
    {
        kprintf("USB: controller registers at %llx are out of reach\n",
                (unsigned long long)address);
    }

    return registers;
}

static void start_controller(const pci_device_t* pci)
{
    xhci_t* xhci = &controllers[controller_count];
    uint32_t size = 0;
    volatile uint32_t* capability = map_registers(pci, &size);

    if (capability == 0)
    {
        return;
    }

    uint32_t op_offset = capability[CAP_LENGTH] & 0xFF;
    uint32_t doorbell_offset = capability[CAP_DBOFF] & ~0x3u;
    uint32_t runtime_offset = capability[CAP_RTSOFF] & ~0x1Fu;
    uint32_t params = capability[CAP_HCSPARAMS1];
    uint32_t params2 = capability[CAP_HCSPARAMS2];
    uint32_t ports = params >> 24;

    ports = ports > XHCI_MAX_PORTS ? XHCI_MAX_PORTS : ports;

    if (op_offset + 0x400 + ports * 16 > size || doorbell_offset >= size ||
        runtime_offset + 0x40 > size)
    {
        return;
    }

    xhci->operational = capability + op_offset / 4;
    xhci->runtime = capability + runtime_offset / 4;
    xhci->doorbells = capability + doorbell_offset / 4;
    xhci->context_size = (capability[CAP_HCCPARAMS1] & HCC_CONTEXT_64) ? 64 : 32;
    xhci->ports = ports;

    take_over(capability, size);

    /* Stop, reset, and wait until it is ready again. */
    xhci->operational[OP_USBCMD] &= ~USBCMD_RUN;

    if (!wait_register(&xhci->operational[OP_USBSTS], USBSTS_HALT, USBSTS_HALT))
    {
        return;
    }

    xhci->operational[OP_USBCMD] = USBCMD_RESET;
    timer_sleep_ms(1); /* some controllers must not be read sooner */

    if (!wait_register(&xhci->operational[OP_USBCMD], USBCMD_RESET, 0) ||
        !wait_register(&xhci->operational[OP_USBSTS], USBSTS_CNR, 0) ||
        !(xhci->operational[OP_PAGESIZE] & 1)) /* 4 KiB pages */
    {
        return;
    }

    uint32_t slots = params & 0xFF;

    xhci->operational[OP_CONFIG] = slots > XHCI_MAX_SLOTS ? XHCI_MAX_SLOTS : slots;

    if (!allocate_structures(xhci, (((params2 >> 21) & 0x1F) << 5) | (params2 >> 27)))
    {
        return;
    }

    xhci->operational[OP_USBCMD] = USBCMD_RUN;

    if (!wait_register(&xhci->operational[OP_USBSTS], USBSTS_HALT, 0))
    {
        return;
    }

    ++controller_count;
    kprintf("USB controller (xHCI) with %u ports\n", (unsigned)ports);

    for (uint32_t i = 0; i < ports; ++i)
    {
        volatile uint32_t* portsc = &xhci->operational[OP_PORTS + i * 4];

        if (!(*portsc & PORTSC_POWER))
        {
            *portsc = (*portsc & PORTSC_KEEP) | PORTSC_POWER;
        }
    }

    timer_sleep_ms(100); /* power on, and devices showing up */

    for (uint32_t i = 0; i < ports && !xhci->dead; ++i)
    {
        /* Devices already there are not new plugs. */
        volatile uint32_t* portsc = &xhci->operational[OP_PORTS + i * 4];
        uint32_t value = *portsc;

        *portsc = (value & PORTSC_KEEP) | (value & PORTSC_CHANGES);
        update_port(xhci, i, 1);
    }
}

void xhci_initialize(void)
{
    const pci_device_t* pci;

    for (uint32_t i = 0; (pci = pci_get_device(i)) != 0 && controller_count < XHCI_CONTROLLERS; ++i)
    {
        if (pci->class_code == XHCI_PCI_CLASS && pci->subclass == XHCI_PCI_SUBCLASS &&
            pci->prog_if == XHCI_PCI_PROG_IF)
        {
            start_controller(pci);
        }
    }

    if (controller_count != 0 && thread_create("usb", poll_thread, 0) == 0)
    {
        kprintf("USB: no memory for the input thread\n");
    }
}

uint32_t xhci_controller_count(void)
{
    return controller_count;
}

uint32_t xhci_hid_count(void)
{
    uint32_t count = 0;

    for (uint32_t i = 0; i < controller_count; ++i)
    {
        for (uint32_t d = 0; d < XHCI_DEVICES; ++d)
        {
            count += controllers[i].devices[d].hid_count;
        }
    }

    return count;
}
