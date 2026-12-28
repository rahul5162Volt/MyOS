#include "acpi.h"
#include "boot_info.h"

#include "paging.h"
#include "string.h"
#include "vm_layout.h"

#define ACPI_RSDP_LENGTH   20 /* the ACPI 1.0 part, which every version has */
#define ACPI_HEADER_LENGTH 36
#define ACPI_MAX_LENGTH    0x10000

/* The BIOS data area holds the segment of the extended BIOS data area here. */
#define BIOS_EBDA_SEGMENT 0x40E
#define BIOS_ROM_START    0xE0000
#define BIOS_ROM_END      0x100000

#define MADT_ENTRIES_OFFSET 44

#define MADT_LOCAL_APIC         0
#define MADT_IO_APIC            1
#define MADT_SOURCE_OVERRIDE    2
#define MADT_LOCAL_APIC_ADDRESS 5
#define MADT_LOCAL_APIC_ENABLED 0x1

static uint16_t acpi_read16(const uint8_t* bytes)
{
    uint16_t value;

    memcpy(&value, bytes, sizeof(value));

    return value;
}

static uint32_t acpi_read32(const uint8_t* bytes)
{
    uint32_t value;

    memcpy(&value, bytes, sizeof(value));

    return value;
}

/* All bytes of a sound structure add up to zero. */
static int acpi_checksum_ok(const uint8_t* bytes, uint32_t length)
{
    uint8_t sum = 0;

    for (uint32_t i = 0; i < length; ++i)
    {
        sum = (uint8_t)(sum + bytes[i]);
    }

    return sum == 0;
}

/* One MADT entry; `length` is its own length byte, already bounds checked. */
static void acpi_parse_madt_entry(const uint8_t* entry, uint8_t length, acpi_madt_t* madt)
{
    uint8_t type = entry[0];

    if (type == MADT_LOCAL_APIC && length >= 8)
    {
        if (acpi_read32(entry + 4) & MADT_LOCAL_APIC_ENABLED)
        {
            ++madt->cpu_count;
        }
    }
    else if (type == MADT_IO_APIC && length >= 12 && madt->io_apic_count < ACPI_MAX_IO_APICS)
    {
        acpi_io_apic_t* io_apic = &madt->io_apics[madt->io_apic_count++];

        io_apic->address = acpi_read32(entry + 4);
        io_apic->gsi_base = acpi_read32(entry + 8);
    }
    else if (type == MADT_SOURCE_OVERRIDE && length >= 10)
    {
        uint8_t source = entry[3];

        if (source < ACPI_ISA_IRQS)
        {
            madt->isa_gsi[source] = acpi_read32(entry + 4);
            madt->isa_flags[source] = acpi_read16(entry + 8);
        }
    }
    else if (type == MADT_LOCAL_APIC_ADDRESS && length >= 12 && acpi_read32(entry + 8) == 0)
    {
        madt->local_apic_address = acpi_read32(entry + 4);
    }
}

int acpi_parse_madt(const void* table, uint32_t size, acpi_madt_t* madt)
{
    const uint8_t* bytes = (const uint8_t*)table;

    if (size < MADT_ENTRIES_OFFSET || memcmp(bytes, "APIC", 4) != 0)
    {
        return 0;
    }

    uint32_t length = acpi_read32(bytes + 4);

    if (length < MADT_ENTRIES_OFFSET || length > size || !acpi_checksum_ok(bytes, length))
    {
        return 0;
    }

    memset(madt, 0, sizeof(*madt));

    madt->local_apic_address = acpi_read32(bytes + ACPI_HEADER_LENGTH);

    /* Unless the table says otherwise, ISA IRQ n is interrupt n. */
    for (uint32_t irq = 0; irq < ACPI_ISA_IRQS; ++irq)
    {
        madt->isa_gsi[irq] = irq;
    }

    uint32_t offset = MADT_ENTRIES_OFFSET;

    while (offset + 2 <= length)
    {
        uint8_t entry_length = bytes[offset + 1];

        if (entry_length < 2 || entry_length > length - offset)
        {
            return 0;
        }

        acpi_parse_madt_entry(bytes + offset, entry_length, madt);

        offset += entry_length;
    }

    return 1;
}

/* The root pointer starts on a 16-byte boundary somewhere in [start, end). */
static const uint8_t* acpi_scan_for_rsdp(uint32_t start, uint32_t end)
{
    for (uint32_t address = start; address + ACPI_RSDP_LENGTH <= end; address += 16)
    {
        const uint8_t* bytes = (const uint8_t*)PHYS_TO_VIRT(address);

        if (memcmp(bytes, "RSD PTR ", 8) == 0 && acpi_checksum_ok(bytes, ACPI_RSDP_LENGTH))
        {
            return bytes;
        }
    }

    return 0;
}

static const uint8_t* acpi_find_rsdp(void)
{
    /* UEFI names it; it need not be in the areas a BIOS uses. */
    uint32_t given = boot_info_rsdp();

    if (given != 0)
    {
        const uint8_t* bytes = (const uint8_t*)paging_map_device(given, ACPI_RSDP_LENGTH, 0);
        int valid = bytes != 0 && memcmp(bytes, "RSD PTR ", 8) == 0 &&
                    acpi_checksum_ok(bytes, ACPI_RSDP_LENGTH);

        return valid ? bytes : 0;
    }

    uint32_t ebda = (uint32_t)acpi_read16((const uint8_t*)PHYS_TO_VIRT(BIOS_EBDA_SEGMENT)) << 4;

    if (ebda >= 0x80000 && ebda < 0xA0000)
    {
        const uint8_t* found = acpi_scan_for_rsdp(ebda, ebda + 1024);

        if (found != 0)
        {
            return found;
        }
    }

    return acpi_scan_for_rsdp(BIOS_ROM_START, BIOS_ROM_END);
}

/*
 * Maps a whole table. It may lie anywhere in physical memory, so it
 * goes into the device window, which is never unmapped: this is for
 * the few tables read once at boot.
 */
static const uint8_t* acpi_map_table(uint32_t physical, uint32_t* length)
{
    const uint8_t* header = (const uint8_t*)paging_map_device(physical, ACPI_HEADER_LENGTH, 0);

    if (header == 0)
    {
        return 0;
    }

    *length = acpi_read32(header + 4);

    if (*length < ACPI_HEADER_LENGTH || *length > ACPI_MAX_LENGTH)
    {
        return 0;
    }

    return (const uint8_t*)paging_map_device(physical, *length, 0);
}

int acpi_read_madt(acpi_madt_t* madt)
{
    const uint8_t* rsdp = acpi_find_rsdp();

    if (rsdp == 0)
    {
        return 0;
    }

    uint32_t root_length;
    const uint8_t* root = acpi_map_table(acpi_read32(rsdp + 16), &root_length);

    if (root == 0 || memcmp(root, "RSDT", 4) != 0 || !acpi_checksum_ok(root, root_length))
    {
        return 0;
    }

    for (uint32_t offset = ACPI_HEADER_LENGTH; offset + 4 <= root_length; offset += 4)
    {
        uint32_t length;
        const uint8_t* table = acpi_map_table(acpi_read32(root + offset), &length);

        if (table != 0 && memcmp(table, "APIC", 4) == 0)
        {
            return acpi_parse_madt(table, length, madt);
        }
    }

    return 0;
}
