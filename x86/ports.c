/* The printer and the serial port, for programs. The second serial port of the PC is the BBC
   Micro's, as the first has a copy of what is on the screen. */
#include "pc.h"

/* The parallel port, and the bits that matter. */
enum {
    LPT1 = 0x378,
    LPT1_STATUS = LPT1 + 1,
    LPT1_CONTROL = LPT1 + 2,
    NOT_BUSY = 0x80,
    STROBE = 0x01, /* for a moment, to say that there is a character */
    SELECTED = 0x0C,
    LONGEST_WAIT = 300, /* ticks. The printer may have no paper, or not be there */
};

enum {
    COM2 = 0x2F8,
    COM2_INTERRUPTS = COM2 + 1,
    COM2_FIFO = COM2 + 2,
    COM2_LINE = COM2 + 3,
    COM2_MODEM = COM2 + 4,
    COM2_STATUS = COM2 + 5,
    SPEED_FOLLOWS = 0x80,
    EIGHT_BITS = 0x03,
    READY = 0x03, /* the two signals that say so to the other end */
    HAS_ARRIVED = 0x01,
    CAN_SEND = 0x20,
    NOT_THERE = 0xFF, /* a status that is all ones is from no port at all */
    HIGHEST_SPEED = 115200,
    USUAL_SPEED = 9600,
};

/* Waits for a bit of a register, but not for ever. */
static bool wait_for(uint16_t port, uint8_t bit)
{
    const uint32_t start = hardware_ticks();

    while ((inb(port) & bit) == 0) {
        if (hardware_ticks() - start > LONGEST_WAIT) {
            return false;
        }
    }
    return true;
}

void hardware_print(uint8_t c)
{
    static bool has_failed; /* so that it isn't waited for again and again */

    if (has_failed || !wait_for(LPT1_STATUS, NOT_BUSY)) {
        has_failed = true;
        return;
    }
    outb(LPT1, c);
    outb(LPT1_CONTROL, SELECTED | STROBE);
    outb(LPT1_CONTROL, SELECTED);
}

/* 8 bits, no parity and 1 stop bit, without interrupts. */
void hardware_serial_start(uint32_t speed)
{
    const uint32_t divisor = HIGHEST_SPEED / speed;

    outb(COM2_INTERRUPTS, 0);
    outb(COM2_LINE, SPEED_FOLLOWS);
    outb(COM2, (uint8_t)divisor);
    outb(COM2_INTERRUPTS, (uint8_t)(divisor >> 8));
    outb(COM2_LINE, EIGHT_BITS);
    outb(COM2_FIFO, 0xC7);
    outb(COM2_MODEM, READY);
}

void hardware_serial_write(uint8_t c)
{
    if (inb(COM2_STATUS) != NOT_THERE && wait_for(COM2_STATUS, CAN_SEND)) {
        outb(COM2, c);
    }
}

bool hardware_serial_read(uint8_t *c)
{
    const uint8_t status = inb(COM2_STATUS);

    if (status == NOT_THERE || (status & HAS_ARRIVED) == 0) {
        return false;
    }
    *c = inb(COM2);
    return true;
}

void ports_start(void)
{
    hardware_serial_start(USUAL_SPEED);
}
