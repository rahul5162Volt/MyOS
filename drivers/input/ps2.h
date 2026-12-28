#ifndef PS2_H
#define PS2_H

/*
 * The PS/2 controller (8042): the keyboard on IRQ1 and the mouse on
 * IRQ12 share its data port.
 */

/*
 * If there is a controller, registers the keyboard and turns the mouse on, if there is one. Call
 * with interrupts off, before IRQ1 and IRQ12 are unmasked.
 */
void ps2_initialize(void);

/* For both interrupts: hands the waiting byte to its driver. */
void ps2_irq_handler(void);

#endif
