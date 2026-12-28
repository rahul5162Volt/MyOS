#ifndef APIC_H
#define APIC_H

/*
 * The local APIC (one per processor: end of interrupt, timer) and the
 * IO-APIC (routes device interrupts to it). Used instead of the PIC and
 * PIT on a PC that has them; irq.h picks.
 */

#include <stdint.h>

#define APIC_SPURIOUS_VECTOR 0xFF

/*
 * Turns both on, with every IO-APIC input masked. Returns 0, having
 * changed nothing, if the CPU has no APIC or the firmware no usable
 * table. Needs paging, and interrupts off.
 */
int apic_initialize(void);

void apic_send_eoi(void);

/* Delivers ISA IRQ `irq` to this processor on `vector`. Returns 0 if no IO-APIC takes it. */
int apic_route_isa_irq(uint8_t irq, uint8_t vector);

/* The vector an ISA IRQ is delivered on, or 0 if it is masked. */
uint8_t apic_isa_vector(uint8_t irq);

/*
 * Starts the local APIC timer at `hz` interrupts a second on `vector`,
 * measured against the PIT. Returns 0 if it could not be measured.
 */
int apic_timer_start(uint32_t hz, uint8_t vector);

uint32_t apic_cpu_count(void);

#endif
