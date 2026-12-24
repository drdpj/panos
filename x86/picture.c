/* A picture on the PC's screen, with 256 colours. The BIOS can't be asked for one from here, so
   this talks to the video chip that QEMU, Bochs and VirtualBox have, which has registers of its own
   for it. On another PC there is no picture, and video.c shows characters. */
#include "pc.h"

/* The chip's registers. The first port takes a register's number, and the next one its value. */
enum {
    INDEX_PORT = 0x1CE,
    DATA_PORT = 0x1CF,
    IDENTITY = 0,
    WIDTH = 1,
    HEIGHT = 2,
    BITS = 3,
    ENABLE = 4,
    FIRST_IDENTITY = 0xB0C2, /* the first with 256 colours at an address of its own */
    LAST_IDENTITY = 0xB0CF,
    ENABLED = 0x01,
    ALL_MEMORY = 0x40, /* in one piece, not through a window */
};

/* The bus that says where the chip's memory is. */
enum {
    PCI_ADDRESS = 0xCF8,
    PCI_DATA = 0xCFC,
    DEVICE_COUNT = 32,
    IDENTITY_REGISTER = 0x00,
    CLASS_REGISTER = 0x08,
    MEMORY_REGISTER = 0x10,
    CLASS_VIDEO = 0x03,
};

/* The colours. */
enum {
    COLOUR_NUMBER = 0x3C8,
    COLOUR_VALUE = 0x3C9,
    COLOUR_SHIFT = 2, /* its values are from 0 to 63 */
};

static inline void outw(uint16_t port, uint16_t value)
{
    __asm__ volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint16_t inw(uint16_t port)
{
    uint16_t value;

    __asm__ volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outl(uint16_t port, uint32_t value)
{
    __asm__ volatile("outl %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint32_t inl(uint16_t port)
{
    uint32_t value;

    __asm__ volatile("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void write_register(uint16_t number, uint16_t value)
{
    outw(INDEX_PORT, number);
    outw(DATA_PORT, value);
}

static bool has_chip(void)
{
    outw(INDEX_PORT, IDENTITY);
    const uint16_t identity = inw(DATA_PORT);

    return identity >= FIRST_IDENTITY && identity <= LAST_IDENTITY;
}

static uint32_t read_bus(uint32_t device, uint32_t number)
{
    const uint32_t enable = 1u << 31;

    outl(PCI_ADDRESS, enable | device << 11 | number);
    return inl(PCI_DATA);
}

/* The address of the video chip's memory, or 0. */
static uint32_t find_memory(void)
{
    for (uint32_t device = 0; device < DEVICE_COUNT; device++) {
        if (read_bus(device, IDENTITY_REGISTER) != UINT32_MAX &&
            read_bus(device, CLASS_REGISTER) >> 24 == CLASS_VIDEO) {
            return read_bus(device, MEMORY_REGISTER) & ~(uint32_t)0xF;
        }
    }
    return 0;
}

uint8_t *hardware_picture(void)
{
    static bool was_looked_for;
    static uint8_t *picture;

    if (was_looked_for) {
        return picture;
    }
    was_looked_for = true;
    if (has_chip()) {
        picture = (uint8_t *)(uintptr_t)find_memory();
    }
    if (picture) {
        write_register(ENABLE, 0);
        write_register(WIDTH, HARDWARE_PICTURE_WIDTH);
        write_register(HEIGHT, HARDWARE_PICTURE_HEIGHT);
        write_register(BITS, 8);
        write_register(ENABLE, ENABLED | ALL_MEMORY);
    }
    return picture;
}

void hardware_set_colour(uint8_t number, uint8_t red, uint8_t green, uint8_t blue)
{
    if (!hardware_picture()) {
        return;
    }
    outb(COLOUR_NUMBER, number);
    outb(COLOUR_VALUE, red >> COLOUR_SHIFT);
    outb(COLOUR_VALUE, green >> COLOUR_SHIFT);
    outb(COLOUR_VALUE, blue >> COLOUR_SHIFT);
}
