#ifndef XHCI_H
#define XHCI_H

#include <stdint.h>

/*
 * The USB 3 host controller (xHCI) of current PCs, for keyboards and
 * mice plugged straight into its ports. It is polled, by a kernel
 * thread that handles reports and plugging once a tick.
 */

/*
 * Takes over every xHCI controller and sets up the keyboards and mice
 * found. Call after pci_initialize(), with the scheduler running.
 */
void xhci_initialize(void);

/* Controllers running, and keyboards and mice on them now. */
uint32_t xhci_controller_count(void);
uint32_t xhci_hid_count(void);

/*
 * The interval field of an interrupt endpoint (125 us * 2^n), from the
 * device's bInterval and its speed.
 */
uint32_t xhci_endpoint_interval(uint32_t speed, uint8_t interval);

#define XHCI_SPEED_FULL  1
#define XHCI_SPEED_LOW   2
#define XHCI_SPEED_HIGH  3
#define XHCI_SPEED_SUPER 4

#endif
