#ifndef PCI_H
#define PCI_H

#include <stdint.h>

/*
 * The PCI bus, read through configuration mechanism #1 (ports 0xCF8 and
 * 0xCFC). The devices are listed once at boot.
 */

#define PCI_MAX_DEVICES 64

/* Class and subclass codes. */
#define PCI_CLASS_BRIDGE  0x06
#define PCI_SUBCLASS_HOST 0x00
#define PCI_NO_VENDOR     0xFFFF

typedef struct
{
    uint8_t bus;
    uint8_t device;
    uint8_t function;
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t class_code;
    uint8_t subclass;
    uint8_t prog_if;
} pci_device_t;

/* One 32-bit configuration register; all ones where there is no device. */
typedef uint32_t (*pci_reader_t)(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset);

uint32_t pci_config_read32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset);
void pci_config_write32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset,
                        uint32_t value);

/*
 * Looks at every bus, device and function. Stores up to `max` devices
 * and returns how many there are.
 */
uint32_t pci_scan(pci_reader_t read, pci_device_t* devices, uint32_t max);

/* Scans the real bus and logs what it found. */
void pci_initialize(void);

/* All that were found, which can be more than PCI_MAX_DEVICES. */
uint32_t pci_found_count(void);

/* 0 past the last stored device. */
const pci_device_t* pci_get_device(uint32_t index);

const char* pci_class_name(uint8_t class_code, uint8_t subclass);

#endif
