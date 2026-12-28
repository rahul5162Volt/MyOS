#include "pci.h"

#include "cpu/cpu.h"
#include "cpu/io.h"
#include "kprintf.h"

#define PCI_ADDRESS_PORT 0xCF8
#define PCI_DATA_PORT    0xCFC
#define PCI_ENABLE       0x80000000u

#define PCI_BUSES     256
#define PCI_SLOTS     32
#define PCI_FUNCTIONS 8

#define PCI_REGISTER_ID     0x00
#define PCI_REGISTER_CLASS  0x08
#define PCI_REGISTER_HEADER 0x0C

#define PCI_MULTIFUNCTION 0x00800000u

static pci_device_t pci_devices[PCI_MAX_DEVICES];
static uint32_t pci_found;

static uint32_t pci_address(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset)
{
    return PCI_ENABLE | ((uint32_t)bus << 16) | ((uint32_t)device << 11) |
           ((uint32_t)function << 8) | (offset & 0xFCu);
}

/* The two port accesses must not be split by another one. */
uint32_t pci_config_read32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset)
{
    uint32_t flags = cpu_irq_save();

    outl(PCI_ADDRESS_PORT, pci_address(bus, device, function, offset));
    uint32_t value = inl(PCI_DATA_PORT);

    cpu_irq_restore(flags);

    return value;
}

void pci_config_write32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset,
                        uint32_t value)
{
    uint32_t flags = cpu_irq_save();

    outl(PCI_ADDRESS_PORT, pci_address(bus, device, function, offset));
    outl(PCI_DATA_PORT, value);

    cpu_irq_restore(flags);
}

uint32_t pci_scan(pci_reader_t read, pci_device_t* devices, uint32_t max)
{
    uint32_t found = 0;

    for (uint32_t bus = 0; bus < PCI_BUSES; ++bus)
    {
        for (uint32_t slot = 0; slot < PCI_SLOTS; ++slot)
        {
            uint32_t functions = 1;

            for (uint32_t function = 0; function < functions; ++function)
            {
                uint32_t id = read(bus, slot, function, PCI_REGISTER_ID);

                if ((id & 0xFFFF) == PCI_NO_VENDOR)
                {
                    continue;
                }

                /* Only function 0 says whether there are others. */
                if (function == 0 && (read(bus, slot, 0, PCI_REGISTER_HEADER) & PCI_MULTIFUNCTION))
                {
                    functions = PCI_FUNCTIONS;
                }

                if (found < max)
                {
                    uint32_t class_register = read(bus, slot, function, PCI_REGISTER_CLASS);

                    devices[found] = (pci_device_t){
                        .bus = bus,
                        .device = slot,
                        .function = function,
                        .vendor_id = id & 0xFFFF,
                        .device_id = id >> 16,
                        .class_code = class_register >> 24,
                        .subclass = (class_register >> 16) & 0xFF,
                        .prog_if = (class_register >> 8) & 0xFF,
                    };
                }

                ++found;
            }
        }
    }

    return found;
}

void pci_initialize(void)
{
    pci_found = pci_scan(pci_config_read32, pci_devices, PCI_MAX_DEVICES);

    kprintf("PCI: %u devices\n", (unsigned)pci_found);

    const pci_device_t* d;

    for (uint32_t i = 0; (d = pci_get_device(i)) != 0; ++i)
    {
        kprintf("  %02x:%02x.%u %04x:%04x class %02x.%02x.%02x %s\n", d->bus, d->device,
                d->function, d->vendor_id, d->device_id, d->class_code, d->subclass, d->prog_if,
                pci_class_name(d->class_code, d->subclass));
    }
}

uint32_t pci_found_count(void)
{
    return pci_found;
}

const pci_device_t* pci_get_device(uint32_t index)
{
    if (index >= pci_found || index >= PCI_MAX_DEVICES)
    {
        return 0;
    }

    return &pci_devices[index];
}

const char* pci_class_name(uint8_t class_code, uint8_t subclass)
{
    static const struct
    {
        uint8_t class_code;
        uint8_t subclass;
        const char* name;
    } names[] = {
        {0x01, 0x01, "IDE controller"},
        {0x01, 0x06, "SATA controller"},
        {0x01, 0x08, "NVMe controller"},
        {0x02, 0x00, "Ethernet"},
        {0x02, 0x80, "Network"},
        {0x03, 0x00, "VGA display"},
        {0x04, 0x01, "Audio"},
        {0x04, 0x03, "HD audio"},
        {PCI_CLASS_BRIDGE, PCI_SUBCLASS_HOST, "Host bridge"},
        {PCI_CLASS_BRIDGE, 0x01, "ISA bridge"},
        {PCI_CLASS_BRIDGE, 0x04, "PCI bridge"},
        {PCI_CLASS_BRIDGE, 0x80, "Other bridge"},
        {0x0C, 0x03, "USB controller"},
        {0x0C, 0x05, "SMBus"},
    };

    for (uint32_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        if (names[i].class_code == class_code && names[i].subclass == subclass)
        {
            return names[i].name;
        }
    }

    return "Other";
}
