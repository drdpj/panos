/* Hard discs, on the PC's two IDE controllers. The processor moves the data itself, a word at a
   time, and waits for the disc without interrupts. That is slow, but every PC and emulator with
   such a controller can do it. */
#include "pc.h"

enum {
    PC_SECTOR = 512,
    PC_SECTOR_WORDS = PC_SECTOR / 2,
    SECTORS_IN_PC_SECTOR = PC_SECTOR / SECTOR_SIZE,
    LONGEST_WAIT = 500,     /* hundredths of a second */
    LARGEST_TRANSFER = 256, /* PC sectors in one command */
};

/* A controller's ports, from its first. The control port is somewhere else. */
enum {
    DATA = 0,
    COUNT = 2,
    ADDRESS_LOW = 3,
    ADDRESS_MIDDLE = 4,
    ADDRESS_HIGH = 5,
    SELECT = 6,
    COMMAND = 7, /* and the status, when it is read */
};

enum {
    STATUS_ERROR = 0x01,
    STATUS_DATA = 0x08,
    STATUS_FAULT = 0x20,
    STATUS_BUSY = 0x80,
};

enum {
    READ_SECTORS = 0x20,
    WRITE_SECTORS = 0x30,
    FLUSH = 0xE7,
    IDENTIFY = 0xEC,
};

/* What IDENTIFY says, in words. */
enum {
    IDENTIFY_ABILITIES = 49,
    HAS_ADDRESSES = 0x200, /* the disc numbers its sectors in one row */
    IDENTIFY_SECTORS = 60, /* and 61 */
};

struct drive {
    struct block_device device; /* first, so that a pointer to one is a pointer to the other */
    uint16_t port;
    uint8_t select; /* the bits that choose this drive and not the other */
};

/* ---- Ports ---- */

static uint16_t in_word(uint16_t port)
{
    uint16_t value;

    __asm__ volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void out_word(uint16_t port, uint16_t value)
{
    __asm__ volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

static uint16_t port_of(const struct drive *drive, int offset)
{
    return (uint16_t)(drive->port + offset);
}

/* ---- Commands ---- */

/* Waits until the drive isn't busy, and has all of the wanted bits in its status. Returns false if
   there is an error, or it takes too long. */
static bool wait_for(const struct drive *drive, uint8_t wanted)
{
    const uint32_t start = hardware_ticks();

    /* The status isn't right until 400 nanoseconds after a command. Each read takes 100 or more. */
    for (int i = 0; i < 4; i++) {
        (void)inb(port_of(drive, COMMAND));
    }
    while (hardware_ticks() - start < LONGEST_WAIT) {
        uint8_t status = inb(port_of(drive, COMMAND));

        if ((status & STATUS_BUSY) == 0) {
            if ((status & (STATUS_ERROR | STATUS_FAULT)) != 0) {
                return false;
            }
            if ((status & wanted) == wanted) {
                return true;
            }
        }
    }
    return false;
}

/* Begins a command for some sectors. */
static bool begin(const struct drive *drive, uint8_t command, uint32_t sector, uint32_t count)
{
    outb(port_of(drive, SELECT), (uint8_t)(drive->select | (sector >> 24 & 15)));
    if (!wait_for(drive, 0)) {
        return false;
    }
    outb(port_of(drive, COUNT), (uint8_t)count); /* 0 means 256 */
    outb(port_of(drive, ADDRESS_LOW), (uint8_t)sector);
    outb(port_of(drive, ADDRESS_MIDDLE), (uint8_t)(sector >> 8));
    outb(port_of(drive, ADDRESS_HIGH), (uint8_t)(sector >> 16));
    outb(port_of(drive, COMMAND), command);
    return true;
}

static void in_sector(const struct drive *drive, uint8_t *to)
{
    for (int i = 0; i < PC_SECTOR_WORDS; i++) {
        uint16_t word = in_word(port_of(drive, DATA));

        to[2 * i] = (uint8_t)word;
        to[(2 * i) + 1] = (uint8_t)(word >> 8);
    }
}

static void out_sector(const struct drive *drive, const uint8_t *from)
{
    for (int i = 0; i < PC_SECTOR_WORDS; i++) {
        out_word(port_of(drive, DATA), (uint16_t)(from[2 * i] | from[(2 * i) + 1] << 8));
    }
}

/* Reads PC sectors. */
static bool read_pc(const struct drive *drive, uint32_t sector, uint32_t count, uint8_t *to)
{
    while (count != 0) {
        uint32_t now = count < LARGEST_TRANSFER ? count : LARGEST_TRANSFER;

        if (!begin(drive, READ_SECTORS, sector, now)) {
            return false;
        }
        for (uint32_t i = 0; i < now; i++) {
            if (!wait_for(drive, STATUS_DATA)) {
                return false;
            }
            in_sector(drive, to);
            to += PC_SECTOR;
        }
        sector += now;
        count -= now;
    }
    return true;
}

/* Writes PC sectors, and waits until they are really on the disc. */
static bool write_pc(const struct drive *drive, uint32_t sector, uint32_t count,
                     const uint8_t *from)
{
    while (count != 0) {
        uint32_t now = count < LARGEST_TRANSFER ? count : LARGEST_TRANSFER;

        if (!begin(drive, WRITE_SECTORS, sector, now)) {
            return false;
        }
        for (uint32_t i = 0; i < now; i++) {
            if (!wait_for(drive, STATUS_DATA)) {
                return false;
            }
            out_sector(drive, from);
            from += PC_SECTOR;
        }
        if (!wait_for(drive, 0)) {
            return false;
        }
        sector += now;
        count -= now;
    }
    outb(port_of(drive, COMMAND), FLUSH);
    return wait_for(drive, 0);
}

/* ---- Sectors of 256 bytes, two in each PC sector ---- */

static bool in_range(const struct block_device *device, uint32_t sector, uint32_t count)
{
    return sector <= device->sector_count && count <= device->sector_count - sector;
}

static bool read_sectors(struct block_device *device, uint32_t sector, uint32_t count, void *to)
{
    const struct drive *drive = (const struct drive *)device;
    uint8_t *bytes = to;
    uint8_t pair[PC_SECTOR];

    if (!in_range(device, sector, count)) {
        return false;
    }
    while (count != 0) {
        if (sector % SECTORS_IN_PC_SECTOR == 0 && count >= SECTORS_IN_PC_SECTOR) {
            uint32_t whole = count / SECTORS_IN_PC_SECTOR;

            if (!read_pc(drive, sector / SECTORS_IN_PC_SECTOR, whole, bytes)) {
                return false;
            }
            bytes += whole * PC_SECTOR;
            sector += whole * SECTORS_IN_PC_SECTOR;
            count -= whole * SECTORS_IN_PC_SECTOR;
        } else {
            if (!read_pc(drive, sector / SECTORS_IN_PC_SECTOR, 1, pair)) {
                return false;
            }
            bytes_copy(bytes, pair + (sector % SECTORS_IN_PC_SECTOR * SECTOR_SIZE), SECTOR_SIZE);
            bytes += SECTOR_SIZE;
            sector++;
            count--;
        }
    }
    return true;
}

static bool write_sectors(struct block_device *device, uint32_t sector, uint32_t count,
                          const void *from)
{
    const struct drive *drive = (const struct drive *)device;
    const uint8_t *bytes = from;
    uint8_t pair[PC_SECTOR];

    if (!in_range(device, sector, count)) {
        return false;
    }
    while (count != 0) {
        uint32_t pc_sector = sector / SECTORS_IN_PC_SECTOR;

        if (sector % SECTORS_IN_PC_SECTOR == 0 && count >= SECTORS_IN_PC_SECTOR) {
            uint32_t whole = count / SECTORS_IN_PC_SECTOR;

            if (!write_pc(drive, pc_sector, whole, bytes)) {
                return false;
            }
            bytes += whole * PC_SECTOR;
            sector += whole * SECTORS_IN_PC_SECTOR;
            count -= whole * SECTORS_IN_PC_SECTOR;
        } else {
            if (!read_pc(drive, pc_sector, 1, pair)) {
                return false;
            }
            bytes_copy(pair + (sector % SECTORS_IN_PC_SECTOR * SECTOR_SIZE), bytes, SECTOR_SIZE);
            if (!write_pc(drive, pc_sector, 1, pair)) {
                return false;
            }
            bytes += SECTOR_SIZE;
            sector++;
            count--;
        }
    }
    return true;
}

/* ---- Finding the drives ---- */

enum {
    NO_INTERRUPTS = 2, /* for the control port */
};

/* Asks a drive about itself. Returns false if it isn't there, or isn't a hard disc that this can
   use. */
static bool identify(struct drive *drive)
{
    uint8_t answer[PC_SECTOR];

    outb(port_of(drive, SELECT), drive->select);
    if (inb(port_of(drive, COMMAND)) == 0xFF) {
        return false; /* there isn't even a controller */
    }
    outb(port_of(drive, COUNT), 0);
    outb(port_of(drive, ADDRESS_LOW), 0);
    outb(port_of(drive, ADDRESS_MIDDLE), 0);
    outb(port_of(drive, ADDRESS_HIGH), 0);
    outb(port_of(drive, COMMAND), IDENTIFY);
    if (inb(port_of(drive, COMMAND)) == 0 || !wait_for(drive, STATUS_DATA)) {
        return false; /* nothing, or a CD drive */
    }
    in_sector(drive, answer);
    if ((bytes_get(answer + (2 * IDENTIFY_ABILITIES), 2) & HAS_ADDRESSES) == 0) {
        return false;
    }

    uint32_t pc_sectors = bytes_get(answer + (2 * IDENTIFY_SECTORS), 4);
    drive->device.sector_count = pc_sectors * SECTORS_IN_PC_SECTOR;
    drive->device.read = read_sectors;
    drive->device.write = write_sectors;
    return pc_sectors != 0;
}

/* Returns hard disc 0 to 3, or null if there isn't one with that number. */
struct block_device *hardware_find_disc(uint32_t number)
{
    static struct drive drives[HARDWARE_MOST_DISCS];
    static const uint16_t ports[] = {0x1F0, 0x170};
    static const uint16_t control_ports[] = {0x3F6, 0x376};
    struct drive *drive = &drives[number];

    drive->port = ports[number / 2];
    drive->select = number % 2 != 0 ? 0xF0 : 0xE0;
    outb(control_ports[number / 2], NO_INTERRUPTS);
    return identify(drive) ? &drive->device : 0;
}
