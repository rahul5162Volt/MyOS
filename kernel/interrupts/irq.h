#ifndef IRQ_H
#define IRQ_H

#include <stdint.h>

/* ISA IRQ n arrives on this vector plus n, whichever controller carries it. */
#define IRQ_FIRST_VECTOR 32

/* Picks the APIC if the PC has one, else the PIC, with every IRQ off. */
void irq_initialize(void);

void irq_enable(uint8_t irq);

int irq_uses_apic(void);

void irq_dispatch(uint32_t vector);

uint32_t irq_get_count(uint8_t irq);

#endif
