#ifndef IRQ_H
#define IRQ_H

#include <stdint.h>

void irq_initialize(void);

void irq_dispatch(uint32_t vector);

uint32_t irq_get_count(uint8_t irq);

#endif
