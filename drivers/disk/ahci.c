#include "ahci.h"

#include <stdint.h>

#include "kprintf.h"
#include "lib/string.h"
#include "memory.h"
#include "paging.h"
#include "pci.h"
#include "time/timer.h"
#include "sync/sync.h"
#include "vm_layout.h"

/* PCI. */
#define AHCI_PCI_CLASS       0x01
#define AHCI_PCI_SUBCLASS    0x06
#define AHCI_PCI_PROG_IF     0x01
#define PCI_REGISTER_COMMAND 0x04
#define PCI_REGISTER_BAR5    0x24
#define PCI_COMMAND_MEMORY   0x0002
#define PCI_COMMAND_MASTER   0x0004

/* Controller registers, as indexes of 32-bit words. */
#define HBA_CAP  0
#define HBA_GHC  1
#define HBA_PI   3 /* which ports exist */
#define HBA_CAP2 9
#define HBA_BOHC 10

#define HBA_CAP_STAGGERED_SPINUP (1u << 27)
#define HBA_GHC_AHCI             (1u << 31)
#define HBA_CAP2_HANDOFF         (1u << 0)
#define HBA_BOHC_FIRMWARE_OWNS   (1u << 0)
#define HBA_BOHC_OS_OWNS         (1u << 1)
#define HBA_BOHC_FIRMWARE_BUSY   (1u << 4)

#define HBA_PORTS      32
#define HBA_PORT_BASE  0x100
#define HBA_PORT_WORDS 32
#define HBA_SIZE       (HBA_PORT_BASE + HBA_PORTS * HBA_PORT_WORDS * 4)

/* Port registers. */
#define PORT_CLB      0
#define PORT_CLB_HIGH 1
#define PORT_FB       2
#define PORT_FB_HIGH  3
#define PORT_IS       4
#define PORT_IE       5
#define PORT_CMD      6
#define PORT_TFD      8 /* the disk's status register */
#define PORT_SIG      9
#define PORT_SSTS     10
#define PORT_SERR     12
#define PORT_CI       14 /* commands issued */

#define PORT_CMD_START      (1u << 0)
#define PORT_CMD_SPIN_UP    (1u << 1)
#define PORT_CMD_POWER_ON   (1u << 2)
#define PORT_CMD_FIS_ENABLE (1u << 4)
#define PORT_CMD_FIS_ON     (1u << 14)
#define PORT_CMD_RUNNING    (1u << 15)

#define PORT_IS_ERRORS    0x78000000u /* task file, host bus and interface errors */
#define PORT_TFD_ERROR    0x21        /* error, device fault */
#define PORT_TFD_BUSY     0x88        /* busy, data request */
#define PORT_SSTS_PRESENT 0x3         /* a device, and the link is up */
#define PORT_SIG_DISK     0x00000101u /* CD drives answer 0xEB140101 */

#define FIS_TO_DEVICE  0x27
#define FIS_IS_COMMAND 0x80
#define FIS_LBA_MODE   0x40
#define FIS_WORDS      5
#define HEADER_WRITE   (1u << 6)

/* Words of the IDENTIFY answer. */
#define ID_MODEL          27
#define ID_MODEL_WORDS    20
#define ID_SECTORS_28     60
#define ID_FEATURES       83
#define ID_FEATURES_LBA48 0x0400
#define ID_SECTORS_48     100
#define ID_SECTOR_SIZE    106
#define ID_LONG_SECTORS   0x5000 /* valid, and logical sectors are longer */
#define ID_SECTOR_VALID   0xD000

/* Register reads before giving up; each takes about 1 us on real hardware. */
#define AHCI_WAIT_LIMIT 10000000
#define AHCI_SPINUP_MS  1000
#define AHCI_MAX_DISKS  4

typedef struct
{
    uint32_t flags;
    uint32_t transferred;
    uint32_t table;
    uint32_t table_high;
    uint32_t reserved[4];
} ahci_header_t;

/* One page per disk: command list, received FIS and our one command table. */
typedef struct
{
    ahci_header_t headers[32];
    uint8_t received[256];
    uint8_t padding[768];
    ahci_table_t table;
} ahci_memory_t;

_Static_assert(sizeof(ahci_memory_t) <= MEMORY_PAGE_SIZE, "one page per port");

typedef struct
{
    volatile uint32_t* registers;
    ahci_memory_t* memory;
    block_device_t device;
} ahci_disk_t;

static ahci_disk_t ahci_disks[AHCI_MAX_DISKS];
static uint32_t ahci_disks_used;

/* One buffer for all disks: callers' memory need not be fit for DMA. */
static uint32_t ahci_pages[AHCI_PAGES];
static mutex_t ahci_lock;

uint32_t ahci_build_command(ahci_table_t* table, uint8_t command, uint32_t lba, uint32_t count,
                            const uint32_t* pages)
{
    uint32_t bytes = count * BLOCK_SECTOR_SIZE;
    uint32_t regions = 0;

    memset(table, 0, sizeof(*table));
    table->fis[0] = FIS_TO_DEVICE;
    table->fis[1] = FIS_IS_COMMAND;
    table->fis[2] = command;
    table->fis[4] = (uint8_t)lba;
    table->fis[5] = (uint8_t)(lba >> 8);
    table->fis[6] = (uint8_t)(lba >> 16);
    table->fis[7] = FIS_LBA_MODE;
    table->fis[8] = (uint8_t)(lba >> 24);
    table->fis[12] = (uint8_t)count;
    table->fis[13] = (uint8_t)(count >> 8);

    for (; bytes > 0; ++regions)
    {
        uint32_t size = bytes < MEMORY_PAGE_SIZE ? bytes : MEMORY_PAGE_SIZE;

        table->regions[regions].address = pages[regions];
        table->regions[regions].size = size - 1;
        bytes -= size;
    }

    return regions;
}

/* Waits until the bits of `mask` in a register are all clear. */
static int ahci_wait_clear(const volatile uint32_t* reg, uint32_t mask)
{
    for (uint32_t i = 0; i < AHCI_WAIT_LIMIT; ++i)
    {
        if (!(*reg & mask))
        {
            return 1;
        }
    }

    return 0;
}

static int ahci_stop_port(volatile uint32_t* port)
{
    port[PORT_CMD] &= ~PORT_CMD_START;

    if (!ahci_wait_clear(&port[PORT_CMD], PORT_CMD_RUNNING))
    {
        return 0;
    }

    port[PORT_CMD] &= ~PORT_CMD_FIS_ENABLE;

    return ahci_wait_clear(&port[PORT_CMD], PORT_CMD_FIS_ON);
}

/* Stopping the port drops any command still in it. */
static void ahci_start_port(volatile uint32_t* port)
{
    port[PORT_SERR] = 0xFFFFFFFF;
    port[PORT_IS] = 0xFFFFFFFF;
    port[PORT_CMD] |= PORT_CMD_FIS_ENABLE;
    ahci_wait_clear(&port[PORT_TFD], PORT_TFD_BUSY);
    port[PORT_CMD] |= PORT_CMD_START;
}

static void ahci_restart_port(volatile uint32_t* port)
{
    ahci_stop_port(port);
    ahci_start_port(port);
}

/* Runs one command on the shared buffer. The lock is held. */
static int ahci_run(ahci_disk_t* disk, uint8_t command, uint32_t lba, uint32_t count)
{
    volatile uint32_t* port = disk->registers;
    ahci_header_t* header = &disk->memory->headers[0];

    /* A thread that was killed mid-transfer leaves its command behind. */
    if (port[PORT_CI] != 0 || (port[PORT_TFD] & PORT_TFD_BUSY))
    {
        ahci_restart_port(port);
    }

    uint32_t regions = ahci_build_command(&disk->memory->table, command, lba, count, ahci_pages);

    header->flags =
        FIS_WORDS | (command == AHCI_CMD_WRITE_DMA ? HEADER_WRITE : 0) | (regions << 16);
    header->transferred = 0;
    port[PORT_IS] = 0xFFFFFFFF;

    /* The descriptors must be in memory before the controller is told. */
    __asm__ volatile("" : : : "memory");
    port[PORT_CI] = 1;

    int done = 0;

    for (uint32_t i = 0; i < AHCI_WAIT_LIMIT && !(port[PORT_IS] & PORT_IS_ERRORS); ++i)
    {
        if (!(port[PORT_CI] & 1))
        {
            done = 1;
            break;
        }
    }

    __asm__ volatile("" : : : "memory");

    if (!done || (port[PORT_IS] & PORT_IS_ERRORS) || (port[PORT_TFD] & PORT_TFD_ERROR))
    {
        ahci_restart_port(port);
        return 0;
    }

    return 1;
}

/* Copies between the caller's memory and the shared buffer. */
static void ahci_copy(uint8_t* bytes, uint32_t size, int to_buffer)
{
    for (uint32_t i = 0; size > 0; ++i)
    {
        uint32_t chunk = size < MEMORY_PAGE_SIZE ? size : MEMORY_PAGE_SIZE;
        void* page = PHYS_TO_VIRT(ahci_pages[i]);

        memcpy(to_buffer ? page : bytes, to_buffer ? bytes : page, chunk);
        bytes += chunk;
        size -= chunk;
    }
}

static int ahci_transfer(ahci_disk_t* disk, uint32_t lba, uint32_t count, uint8_t* bytes,
                         uint8_t command)
{
    int write = command == AHCI_CMD_WRITE_DMA;
    int ok = 1;

    mutex_lock(&ahci_lock);

    while (ok && count > 0)
    {
        uint32_t chunk = count < AHCI_MAX_PER_COMMAND ? count : AHCI_MAX_PER_COMMAND;
        uint32_t size = chunk * BLOCK_SECTOR_SIZE;

        if (write)
        {
            ahci_copy(bytes, size, 1);
        }

        ok = ahci_run(disk, command, lba, chunk);

        if (ok && !write)
        {
            ahci_copy(bytes, size, 0);
        }

        lba += chunk;
        count -= chunk;
        bytes += size;
    }

    /* A write returns only once the data has left the disk's cache. */
    if (ok && write)
    {
        ok = ahci_run(disk, AHCI_CMD_FLUSH, 0, 0);
    }

    mutex_unlock(&ahci_lock);

    return ok;
}

static int ahci_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    return ahci_transfer(device->driver_data, lba, count, buffer, AHCI_CMD_READ_DMA);
}

static int ahci_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    return ahci_transfer(device->driver_data, lba, count, (uint8_t*)buffer, AHCI_CMD_WRITE_DMA);
}

/* A page the controller can be given and the kernel can touch, or 0. */
static uint32_t ahci_allocate_page(void)
{
    uint32_t page =
        (uint32_t)(uintptr_t)memory_allocate_page_below(KERNEL_DIRECT_MAP_PHYSICAL_LIMIT);

    if (page != 0)
    {
        memset(PHYS_TO_VIRT(page), 0, MEMORY_PAGE_SIZE);
    }

    return page;
}

static int ahci_allocate_buffer(void)
{
    for (uint32_t i = 0; i < AHCI_PAGES; ++i)
    {
        if (ahci_pages[i] == 0 && (ahci_pages[i] = ahci_allocate_page()) == 0)
        {
            return 0;
        }
    }

    return 1;
}

/* The model name is padded with spaces, two characters per word, swapped. */
static void ahci_model(const uint16_t* words, char* model)
{
    uint32_t length = 0;

    for (uint32_t i = 0; i < ID_MODEL_WORDS; ++i)
    {
        model[length++] = (char)(words[ID_MODEL + i] >> 8);
        model[length++] = (char)words[ID_MODEL + i];
    }

    while (length > 0 && model[length - 1] == ' ')
    {
        --length;
    }

    model[length] = '\0';
}

/* The disk's size, or 0 if this driver can't use it. */
static uint32_t ahci_sector_count(const uint16_t* words)
{
    if ((words[ID_SECTOR_SIZE] & ID_SECTOR_VALID) == ID_LONG_SECTORS ||
        !(words[ID_FEATURES] & ID_FEATURES_LBA48))
    {
        return 0;
    }

    /* The block layer counts in 32 bits: a larger disk is cut at 2 TiB. */
    if (words[ID_SECTORS_48 + 2] != 0 || words[ID_SECTORS_48 + 3] != 0)
    {
        return 0xFFFFFFFF;
    }

    return words[ID_SECTORS_48] | ((uint32_t)words[ID_SECTORS_48 + 1] << 16);
}

/* Returns 1 if a disk is connected and its link is up. */
static int ahci_port_present(volatile uint32_t* port, uint32_t capabilities)
{
    port[PORT_CMD] |= PORT_CMD_SPIN_UP | PORT_CMD_POWER_ON;

    /* With staggered spin-up the link only comes up after the line above. */
    if (capabilities & HBA_CAP_STAGGERED_SPINUP)
    {
        for (uint32_t ms = 0; ms < AHCI_SPINUP_MS && (port[PORT_SSTS] & 0xF) == 0; ms += 10)
        {
            timer_sleep_ms(10);
        }
    }

    return (port[PORT_SSTS] & 0xF) == PORT_SSTS_PRESENT && port[PORT_SIG] == PORT_SIG_DISK;
}

static void ahci_add_disk(volatile uint32_t* registers, uint32_t capabilities)
{
    if (ahci_disks_used == AHCI_MAX_DISKS || !ahci_port_present(registers, capabilities) ||
        !ahci_stop_port(registers) || !ahci_allocate_buffer())
    {
        return;
    }

    uint32_t page = ahci_allocate_page();

    if (page == 0)
    {
        return;
    }

    ahci_disk_t* disk = &ahci_disks[ahci_disks_used];

    disk->registers = registers;
    disk->memory = PHYS_TO_VIRT(page);
    disk->memory->headers[0].table = page + __builtin_offsetof(ahci_memory_t, table);

    registers[PORT_IE] = 0;
    registers[PORT_CLB] = page + __builtin_offsetof(ahci_memory_t, headers);
    registers[PORT_CLB_HIGH] = 0;
    registers[PORT_FB] = page + __builtin_offsetof(ahci_memory_t, received);
    registers[PORT_FB_HIGH] = 0;
    ahci_start_port(registers);

    mutex_lock(&ahci_lock);

    int identified = ahci_run(disk, AHCI_CMD_IDENTIFY, 0, 1);
    const uint16_t* words = PHYS_TO_VIRT(ahci_pages[0]);
    uint32_t sectors = identified ? ahci_sector_count(words) : 0;
    char model[ID_MODEL_WORDS * 2 + 1];

    if (identified)
    {
        ahci_model(words, model);
    }

    mutex_unlock(&ahci_lock);

    block_device_t* device = &disk->device;
    char name[sizeof(device->name)] = {'s', 'a', 't', 'a', (char)('0' + ahci_disks_used)};

    memcpy(device->name, name, sizeof(name));
    device->sector_count = sectors;
    device->read = ahci_read;
    device->write = ahci_write;
    device->driver_data = disk;

    if (sectors == 0 || !block_register(device))
    {
        ahci_stop_port(registers);
        memory_free_page((void*)(uintptr_t)page);
        return;
    }

    ++ahci_disks_used;
    kprintf("Disk %s: %s, %u sectors (%u KiB)\n", device->name, model, (unsigned)sectors,
            (unsigned)(sectors / 2));
}

/* Asks firmware that still drives the controller to let go of it. */
static void ahci_take_over(volatile uint32_t* hba)
{
    if (!(hba[HBA_CAP2] & HBA_CAP2_HANDOFF))
    {
        return;
    }

    hba[HBA_BOHC] |= HBA_BOHC_OS_OWNS;
    ahci_wait_clear(&hba[HBA_BOHC], HBA_BOHC_FIRMWARE_OWNS);
    ahci_wait_clear(&hba[HBA_BOHC], HBA_BOHC_FIRMWARE_BUSY);
}

static void ahci_start_controller(const pci_device_t* pci)
{
    uint32_t base = pci_config_read32(pci->bus, pci->device, pci->function, PCI_REGISTER_BAR5);

    /* An I/O BAR or none: nothing to map. */
    if ((base & 1) || (base &= ~0xFu) == 0)
    {
        return;
    }

    /* The status half is write-one-to-clear: write zeros there. */
    uint32_t command =
        pci_config_read32(pci->bus, pci->device, pci->function, PCI_REGISTER_COMMAND) & 0xFFFF;

    pci_config_write32(pci->bus, pci->device, pci->function, PCI_REGISTER_COMMAND,
                       command | PCI_COMMAND_MEMORY | PCI_COMMAND_MASTER);

    volatile uint32_t* hba = paging_map_device(base, HBA_SIZE, PAGE_WRITABLE | PAGE_CACHE_DISABLE);

    if (hba == 0)
    {
        return;
    }

    hba[HBA_GHC] |= HBA_GHC_AHCI;
    ahci_take_over(hba);

    uint32_t ports = hba[HBA_PI];

    for (uint32_t i = 0; i < HBA_PORTS; ++i)
    {
        if (ports & (1u << i))
        {
            ahci_add_disk(hba + HBA_PORT_BASE / 4 + i * HBA_PORT_WORDS, hba[HBA_CAP]);
        }
    }
}

void ahci_initialize(void)
{
    const pci_device_t* pci;

    for (uint32_t i = 0; (pci = pci_get_device(i)) != 0; ++i)
    {
        if (pci->class_code == AHCI_PCI_CLASS && pci->subclass == AHCI_PCI_SUBCLASS &&
            pci->prog_if == AHCI_PCI_PROG_IF)
        {
            ahci_start_controller(pci);
        }
    }
}

uint32_t ahci_disk_count(void)
{
    return ahci_disks_used;
}

block_device_t* ahci_first_disk(void)
{
    return ahci_disks_used != 0 ? &ahci_disks[0].device : 0;
}
