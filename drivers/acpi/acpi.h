#ifndef ACPI_H
#define ACPI_H

/*
 * The few ACPI tables MyOS reads. The only one so far is the MADT,
 * which says where the interrupt controllers are.
 */

#include <stdint.h>

#define ACPI_MAX_IO_APICS 4
#define ACPI_ISA_IRQS     16

/* Flags of an ISA interrupt's wiring, as the MADT writes them. */
#define ACPI_IRQ_POLARITY_MASK 0x3
#define ACPI_IRQ_ACTIVE_LOW    0x3
#define ACPI_IRQ_TRIGGER_MASK  0xC
#define ACPI_IRQ_LEVEL         0xC

typedef struct
{
    uint32_t address; /* physical */
    uint32_t gsi_base;
} acpi_io_apic_t;

typedef struct
{
    uint32_t local_apic_address; /* physical */
    uint32_t cpu_count;          /* enabled processors */
    uint32_t io_apic_count;
    acpi_io_apic_t io_apics[ACPI_MAX_IO_APICS];

    /* Where each ISA IRQ arrives: its global system interrupt and wiring. */
    uint32_t isa_gsi[ACPI_ISA_IRQS];
    uint16_t isa_flags[ACPI_ISA_IRQS];
} acpi_madt_t;

/*
 * Reads a MADT that lies in memory, header included, of at most `size`
 * bytes. Returns 0 if it is not a sound MADT.
 */
int acpi_parse_madt(const void* table, uint32_t size, acpi_madt_t* madt);

/* Finds the firmware's MADT and reads it. Needs paging. Returns 0 if there is none. */
int acpi_read_madt(acpi_madt_t* madt);

#endif
