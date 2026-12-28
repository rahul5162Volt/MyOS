#include "ata.h"

#include <stdint.h>

#include "block.h"
#include "io.h"
#include "kprintf.h"
#include "sync/sync.h"
#include "time/timer.h"

/* Primary channel registers. */
#define ATA_DATA         0x1F0
#define ATA_SECTOR_COUNT 0x1F2
#define ATA_LBA_LOW      0x1F3
#define ATA_LBA_MID      0x1F4
#define ATA_LBA_HIGH     0x1F5
#define ATA_DRIVE        0x1F6
#define ATA_STATUS       0x1F7 /* read */
#define ATA_COMMAND      0x1F7 /* write */
#define ATA_CONTROL      0x3F6 /* write; reads as status without side effects */

#define ATA_STATUS_ERR  0x01
#define ATA_STATUS_DRQ  0x08 /* ready to move data */
#define ATA_STATUS_DF   0x20 /* drive fault */
#define ATA_STATUS_BSY  0x80
#define ATA_STATUS_NONE 0xFF /* nothing drives the bus: no channel */

#define ATA_CONTROL_NO_IRQ 0x02
#define ATA_CONTROL_RESET  0x04

#define ATA_DRIVE_LBA   0xE0
#define ATA_DRIVE_SLAVE 0x10

#define ATA_CMD_READ     0x20
#define ATA_CMD_WRITE    0x30
#define ATA_CMD_FLUSH    0xE7
#define ATA_CMD_IDENTIFY 0xEC

/* Words of the IDENTIFY answer. */
#define ATA_ID_MODEL        27
#define ATA_ID_MODEL_WORDS  20
#define ATA_ID_CAPABILITIES 49
#define ATA_ID_SECTORS      60
#define ATA_ID_HAS_LBA      0x0200

#define ATA_WORDS_PER_SECTOR (BLOCK_SECTOR_SIZE / 2)
#define ATA_MAX_PER_COMMAND  255
#define ATA_DRIVES           2

static block_device_t ata_devices[ATA_DRIVES];
static mutex_t ata_lock; /* both drives share one set of registers */

static uint16_t ata_read_data(void)
{
    uint16_t value;

    __asm__ volatile("inw %1, %0" : "=a"(value) : "Nd"((uint16_t)ATA_DATA));

    return value;
}

static void ata_write_data(uint16_t value)
{
    __asm__ volatile("outw %0, %1" : : "a"(value), "Nd"((uint16_t)ATA_DATA));
}

/* The drive needs 400 ns after a command before its status is valid. */
static void ata_delay(void)
{
    for (int i = 0; i < 4; ++i)
    {
        inb(ATA_CONTROL);
    }
}

static int ata_wait_not_busy(void)
{
    uint64_t deadline = timer_deadline(BLOCK_WAIT_MS);

    do
    {
        if (!(inb(ATA_STATUS) & ATA_STATUS_BSY))
        {
            return 1;
        }
    } while (!timer_expired(deadline));

    return 0;
}

static int ata_wait_data(void)
{
    uint64_t deadline = timer_deadline(BLOCK_WAIT_MS);

    do
    {
        uint8_t status = inb(ATA_STATUS);

        if (status & ATA_STATUS_BSY)
        {
            continue;
        }

        if (status & (ATA_STATUS_ERR | ATA_STATUS_DF))
        {
            return 0;
        }

        if (status & ATA_STATUS_DRQ)
        {
            return 1;
        }
    } while (!timer_expired(deadline));

    return 0;
}

static void ata_reset(void)
{
    outb(ATA_CONTROL, ATA_CONTROL_RESET | ATA_CONTROL_NO_IRQ);
    ata_delay();
    outb(ATA_CONTROL, ATA_CONTROL_NO_IRQ);
    ata_delay();
    ata_wait_not_busy();
}

/* Selects the drive and hands it a command for `count` sectors at `lba`. */
static int ata_start(uint32_t drive, uint32_t lba, uint32_t count, uint8_t command)
{
    /* A thread that was killed mid-transfer leaves the drive waiting. */
    if (inb(ATA_STATUS) & (ATA_STATUS_BSY | ATA_STATUS_DRQ))
    {
        ata_reset();
    }

    outb(ATA_DRIVE,
         (uint8_t)(ATA_DRIVE_LBA | (drive ? ATA_DRIVE_SLAVE : 0) | ((lba >> 24) & 0x0F)));
    ata_delay();

    if (!ata_wait_not_busy())
    {
        return 0;
    }

    outb(ATA_SECTOR_COUNT, (uint8_t)count);
    outb(ATA_LBA_LOW, (uint8_t)lba);
    outb(ATA_LBA_MID, (uint8_t)(lba >> 8));
    outb(ATA_LBA_HIGH, (uint8_t)(lba >> 16));
    outb(ATA_COMMAND, command);
    ata_delay();

    return 1;
}

static int ata_finish(void)
{
    return ata_wait_not_busy() && !(inb(ATA_STATUS) & (ATA_STATUS_ERR | ATA_STATUS_DF));
}

/* One command of at most ATA_MAX_PER_COMMAND sectors. */
static int ata_read_command(uint32_t drive, uint32_t lba, uint32_t count, uint8_t* buffer)
{
    if (!ata_start(drive, lba, count, ATA_CMD_READ))
    {
        return 0;
    }

    for (uint32_t sector = 0; sector < count; ++sector)
    {
        if (!ata_wait_data())
        {
            return 0;
        }

        for (uint32_t i = 0; i < ATA_WORDS_PER_SECTOR; ++i)
        {
            uint16_t word = ata_read_data();

            *buffer++ = (uint8_t)word;
            *buffer++ = (uint8_t)(word >> 8);
        }

        ata_delay();
    }

    return ata_finish();
}

static int ata_write_command(uint32_t drive, uint32_t lba, uint32_t count, const uint8_t* buffer)
{
    if (!ata_start(drive, lba, count, ATA_CMD_WRITE))
    {
        return 0;
    }

    for (uint32_t sector = 0; sector < count; ++sector)
    {
        if (!ata_wait_data())
        {
            return 0;
        }

        for (uint32_t i = 0; i < ATA_WORDS_PER_SECTOR; ++i, buffer += 2)
        {
            ata_write_data((uint16_t)(buffer[0] | (buffer[1] << 8)));
        }

        ata_delay();
    }

    return ata_finish();
}

static uint32_t ata_drive_of(const block_device_t* device)
{
    return (uint32_t)(device - ata_devices);
}

static uint32_t ata_chunk(uint32_t count)
{
    return count < ATA_MAX_PER_COMMAND ? count : ATA_MAX_PER_COMMAND;
}

static int ata_read(block_device_t* device, uint32_t lba, uint32_t count, void* buffer)
{
    uint8_t* bytes = buffer;
    int ok = 1;

    mutex_lock(&ata_lock);

    while (ok && count > 0)
    {
        uint32_t chunk = ata_chunk(count);

        ok = ata_read_command(ata_drive_of(device), lba, chunk, bytes);
        lba += chunk;
        count -= chunk;
        bytes += chunk * BLOCK_SECTOR_SIZE;
    }

    if (!ok)
    {
        ata_reset();
    }

    mutex_unlock(&ata_lock);

    return ok;
}

/* Returns only once the data has left the drive's write cache. */
static int ata_write(block_device_t* device, uint32_t lba, uint32_t count, const void* buffer)
{
    const uint8_t* bytes = buffer;
    int ok = 1;

    mutex_lock(&ata_lock);

    while (ok && count > 0)
    {
        uint32_t chunk = ata_chunk(count);

        ok = ata_write_command(ata_drive_of(device), lba, chunk, bytes);
        lba += chunk;
        count -= chunk;
        bytes += chunk * BLOCK_SECTOR_SIZE;
    }

    ok = ok && ata_start(ata_drive_of(device), 0, 0, ATA_CMD_FLUSH) && ata_finish();

    if (!ok)
    {
        ata_reset();
    }

    mutex_unlock(&ata_lock);

    return ok;
}

/* Fills `words` with the drive's description. Returns 0 if there is no disk. */
static int ata_identify(uint32_t drive, uint16_t* words)
{
    if (!ata_start(drive, 0, 0, ATA_CMD_IDENTIFY))
    {
        return 0;
    }

    uint8_t status = inb(ATA_STATUS);

    if (status == 0 || status == ATA_STATUS_NONE || !ata_wait_not_busy())
    {
        return 0;
    }

    /* CD drives refuse the command and leave their signature here. */
    if (inb(ATA_LBA_MID) != 0 || inb(ATA_LBA_HIGH) != 0 || !ata_wait_data())
    {
        return 0;
    }

    for (uint32_t i = 0; i < ATA_WORDS_PER_SECTOR; ++i)
    {
        words[i] = ata_read_data();
    }

    return 1;
}

/* The model name is padded with spaces, two characters per word, swapped. */
static void ata_model(const uint16_t* words, char* model)
{
    uint32_t length = 0;

    for (uint32_t i = 0; i < ATA_ID_MODEL_WORDS; ++i)
    {
        model[length++] = (char)(words[ATA_ID_MODEL + i] >> 8);
        model[length++] = (char)words[ATA_ID_MODEL + i];
    }

    while (length > 0 && model[length - 1] == ' ')
    {
        --length;
    }

    model[length] = '\0';
}

void ata_initialize(void)
{
    static uint16_t words[ATA_WORDS_PER_SECTOR];
    char model[ATA_ID_MODEL_WORDS * 2 + 1];

    if (inb(ATA_STATUS) == ATA_STATUS_NONE)
    {
        kprintf("ATA: no controller\n");
        return;
    }

    outb(ATA_CONTROL, ATA_CONTROL_NO_IRQ);

    for (uint32_t drive = 0; drive < ATA_DRIVES; ++drive)
    {
        if (!ata_identify(drive, words) || !(words[ATA_ID_CAPABILITIES] & ATA_ID_HAS_LBA))
        {
            continue;
        }

        block_device_t* device = &ata_devices[drive];

        device->name[0] = 'a';
        device->name[1] = 't';
        device->name[2] = 'a';
        device->name[3] = (char)('0' + drive);
        device->sector_count = words[ATA_ID_SECTORS] | ((uint32_t)words[ATA_ID_SECTORS + 1] << 16);
        device->read = ata_read;
        device->write = ata_write;

        if (device->sector_count == 0 || !block_register(device))
        {
            continue;
        }

        ata_model(words, model);
        kprintf("Disk %s: %s, %u sectors (%u KiB)\n", device->name, model,
                (unsigned)device->sector_count, (unsigned)(device->sector_count / 2));
    }
}
