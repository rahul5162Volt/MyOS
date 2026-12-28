#include "kernel_test_pci.h"

#include "pci.h"

/*
 * A made-up bus: one plain device that also answers on function 1, one
 * with functions 0 and 3, and one on the last bus.
 */
static uint32_t test_pci_read(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset)
{
    int plain = bus == 0 && device == 1 && function <= 1;
    int multi = bus == 0 && device == 2 && (function == 0 || function == 3);
    int far = bus == 255 && device == 31 && function == 0;

    if (!plain && !multi && !far)
    {
        return 0xFFFFFFFF;
    }

    switch (offset)
    {
        case 0x00:
            return ((uint32_t)(0x1000 + device * 8 + function) << 16) | 0x1234;
        case 0x08:
            return 0x01060100; /* class 01, subclass 06, interface 01 */
        case 0x0C:
            return multi ? 0x00800000 : 0;
        default:
            return 0;
    }
}

int test_pci_scan(void)
{
    pci_device_t devices[4];

    if (pci_scan(test_pci_read, devices, 4) != 4)
    {
        return 0;
    }

    int order = devices[0].device == 1 && devices[1].device == 2 && devices[1].function == 0 &&
                devices[2].function == 3 && devices[3].bus == 255 && devices[3].device == 31;

    int fields = devices[2].vendor_id == 0x1234 && devices[2].device_id == 0x1013 &&
                 devices[2].class_code == 0x01 && devices[2].subclass == 0x06 &&
                 devices[2].prog_if == 0x01;

    /* A short list counts everything and stores no more than it holds. */
    devices[1].bus = 77;

    return order && fields && pci_scan(test_pci_read, devices, 1) == 4 && devices[1].bus == 77;
}

int test_pci_host_bridge(void)
{
    const pci_device_t* d;

    for (uint32_t i = 0; (d = pci_get_device(i)) != 0; ++i)
    {
        if (d->class_code == PCI_CLASS_BRIDGE && d->subclass == PCI_SUBCLASS_HOST)
        {
            return d->vendor_id != PCI_NO_VENDOR;
        }
    }

    return 0;
}
