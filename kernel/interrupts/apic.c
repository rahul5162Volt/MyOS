#include "apic.h"

#include <cpuid.h>

#include "acpi.h"
#include "paging.h"
#include "pit.h"

#define CPUID_FEATURE_APIC (1u << 9)

#define MSR_APIC_BASE    0x1B
#define APIC_BASE_X2APIC (1u << 10)
#define APIC_BASE_ENABLE (1u << 11)

/* Local APIC registers, as byte offsets. */
#define LAPIC_ID            0x020
#define LAPIC_TASK_PRIORITY 0x080
#define LAPIC_EOI           0x0B0
#define LAPIC_SPURIOUS      0x0F0
#define LAPIC_LVT_TIMER     0x320
#define LAPIC_LVT_LINT0     0x350
#define LAPIC_LVT_ERROR     0x370
#define LAPIC_TIMER_INITIAL 0x380
#define LAPIC_TIMER_CURRENT 0x390
#define LAPIC_TIMER_DIVIDE  0x3E0
#define LAPIC_SIZE          0x400

#define LAPIC_SOFTWARE_ENABLE (1u << 8)
#define LAPIC_LVT_MASKED      (1u << 16)
#define LAPIC_TIMER_PERIODIC  (1u << 17)
#define LAPIC_DIVIDE_BY_16    0x3

/* The IO-APIC is reached through an index register and a data window. */
#define IOAPIC_SELECT  0x00
#define IOAPIC_WINDOW  0x10
#define IOAPIC_SIZE    0x20
#define IOAPIC_VERSION 0x01
#define IOAPIC_TABLE   0x10

#define IOAPIC_ACTIVE_LOW (1u << 13)
#define IOAPIC_LEVEL      (1u << 15)
#define IOAPIC_MASKED     (1u << 16)

#define CALIBRATION_MS      10
#define CALIBRATION_ROUNDS  3
#define CALIBRATION_MINIMUM 1000 /* timer counts in 10 ms; far below any real APIC */

typedef struct
{
    volatile uint32_t* registers;
    uint32_t gsi_base;
    uint32_t inputs;
} apic_io_t;

static acpi_madt_t apic_madt;
static volatile uint32_t* apic_local;
static apic_io_t apic_io[ACPI_MAX_IO_APICS];
static uint32_t apic_io_count;

static uint32_t lapic_read(uint32_t offset)
{
    return apic_local[offset / 4];
}

static void lapic_write(uint32_t offset, uint32_t value)
{
    apic_local[offset / 4] = value;
}

static uint32_t ioapic_read(const apic_io_t* io, uint32_t index)
{
    io->registers[IOAPIC_SELECT / 4] = index;

    return io->registers[IOAPIC_WINDOW / 4];
}

static void ioapic_write(const apic_io_t* io, uint32_t index, uint32_t value)
{
    io->registers[IOAPIC_SELECT / 4] = index;
    io->registers[IOAPIC_WINDOW / 4] = value;
}

static volatile uint32_t* apic_map(uint32_t physical, uint32_t size)
{
    return (volatile uint32_t*)paging_map_device(
        physical, size, PAGE_WRITABLE | PAGE_CACHE_DISABLE | PAGE_WRITE_THROUGH);
}

static int apic_cpu_has_one(void)
{
    /* __get_cpuid wants unsigned int; uint32_t is unsigned long on i686-elf. */
    unsigned int a;
    unsigned int b;
    unsigned int c;
    unsigned int d;

    return __get_cpuid(1, &a, &b, &c, &d) && (d & CPUID_FEATURE_APIC) != 0;
}

/* Sets the MSR enable bit. Returns 0 if the firmware left the APIC in x2APIC mode. */
static int apic_enable_in_msr(void)
{
    uint32_t low;
    uint32_t high;

    __asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(MSR_APIC_BASE));

    if (low & APIC_BASE_X2APIC)
    {
        return 0;
    }

    __asm__ volatile("wrmsr" : : "a"(low | APIC_BASE_ENABLE), "d"(high), "c"(MSR_APIC_BASE));

    return 1;
}

/* Maps every IO-APIC and masks all its inputs. */
static int apic_setup_io(void)
{
    apic_io_count = 0;

    for (uint32_t i = 0; i < apic_madt.io_apic_count; ++i)
    {
        apic_io_t* io = &apic_io[apic_io_count];

        io->registers = apic_map(apic_madt.io_apics[i].address, IOAPIC_SIZE);

        if (io->registers == 0)
        {
            continue;
        }

        io->gsi_base = apic_madt.io_apics[i].gsi_base;
        io->inputs = ((ioapic_read(io, IOAPIC_VERSION) >> 16) & 0xFF) + 1;

        for (uint32_t input = 0; input < io->inputs; ++input)
        {
            ioapic_write(io, IOAPIC_TABLE + input * 2, IOAPIC_MASKED);
        }

        ++apic_io_count;
    }

    return apic_io_count > 0;
}

/* The IO-APIC input an ISA IRQ is wired to, or 0 if none has it. */
static const apic_io_t* apic_find_input(uint8_t irq, uint32_t* input)
{
    if (irq >= ACPI_ISA_IRQS)
    {
        return 0;
    }

    uint32_t gsi = apic_madt.isa_gsi[irq];

    for (uint32_t i = 0; i < apic_io_count; ++i)
    {
        if (gsi >= apic_io[i].gsi_base && gsi - apic_io[i].gsi_base < apic_io[i].inputs)
        {
            *input = gsi - apic_io[i].gsi_base;

            return &apic_io[i];
        }
    }

    return 0;
}

int apic_initialize(void)
{
    if (!apic_cpu_has_one() || !acpi_read_madt(&apic_madt))
    {
        return 0;
    }

    apic_local = apic_map(apic_madt.local_apic_address, LAPIC_SIZE);

    uint32_t input;

    /* The keyboard must be reachable, or the PIC is the better choice. */
    if (apic_local == 0 || !apic_setup_io() || apic_find_input(1, &input) == 0 ||
        !apic_enable_in_msr())
    {
        return 0;
    }

    lapic_write(LAPIC_TASK_PRIORITY, 0);
    lapic_write(LAPIC_LVT_TIMER, LAPIC_LVT_MASKED);
    lapic_write(LAPIC_LVT_ERROR, LAPIC_LVT_MASKED);

    /* LINT0 carries the PIC's output; nothing comes that way any more. */
    lapic_write(LAPIC_LVT_LINT0, LAPIC_LVT_MASKED);

    lapic_write(LAPIC_SPURIOUS, LAPIC_SOFTWARE_ENABLE | APIC_SPURIOUS_VECTOR);

    return 1;
}

void apic_send_eoi(void)
{
    lapic_write(LAPIC_EOI, 0);
}

int apic_route_isa_irq(uint8_t irq, uint8_t vector)
{
    uint32_t input;
    const apic_io_t* io = apic_find_input(irq, &input);

    if (io == 0)
    {
        return 0;
    }

    uint32_t low = vector;
    uint16_t flags = apic_madt.isa_flags[irq];

    /* ISA interrupts are edge-triggered and active high unless overridden. */
    if ((flags & ACPI_IRQ_POLARITY_MASK) == ACPI_IRQ_ACTIVE_LOW)
    {
        low |= IOAPIC_ACTIVE_LOW;
    }

    if ((flags & ACPI_IRQ_TRIGGER_MASK) == ACPI_IRQ_LEVEL)
    {
        low |= IOAPIC_LEVEL;
    }

    /* Destination first: writing the low half unmasks. */
    ioapic_write(io, IOAPIC_TABLE + input * 2 + 1, lapic_read(LAPIC_ID) & 0xFF000000u);
    ioapic_write(io, IOAPIC_TABLE + input * 2, low);

    return 1;
}

uint8_t apic_isa_vector(uint8_t irq)
{
    uint32_t input;
    const apic_io_t* io = apic_find_input(irq, &input);

    if (io == 0)
    {
        return 0;
    }

    uint32_t low = ioapic_read(io, IOAPIC_TABLE + input * 2);

    return (low & IOAPIC_MASKED) ? 0 : (uint8_t)low;
}

int apic_timer_start(uint32_t hz, uint8_t vector)
{
    uint32_t fewest = 0xFFFFFFFFu;

    lapic_write(LAPIC_TIMER_DIVIDE, LAPIC_DIVIDE_BY_16);

    /* A stall (firmware, a busy host) only adds counts, so the fewest is the truest. */
    for (int round = 0; round < CALIBRATION_ROUNDS; ++round)
    {
        lapic_write(LAPIC_TIMER_INITIAL, 0xFFFFFFFFu);

        if (!pit_wait_ms(CALIBRATION_MS))
        {
            return 0;
        }

        uint32_t counted = 0xFFFFFFFFu - lapic_read(LAPIC_TIMER_CURRENT);

        if (counted < fewest)
        {
            fewest = counted;
        }
    }

    lapic_write(LAPIC_TIMER_INITIAL, 0);

    if (fewest < CALIBRATION_MINIMUM)
    {
        return 0;
    }

    uint32_t per_interrupt = (uint32_t)((uint64_t)fewest * (1000 / CALIBRATION_MS) / hz);

    lapic_write(LAPIC_LVT_TIMER, LAPIC_TIMER_PERIODIC | vector);
    lapic_write(LAPIC_TIMER_INITIAL, per_interrupt);

    return 1;
}

uint32_t apic_cpu_count(void)
{
    return apic_madt.cpu_count;
}
