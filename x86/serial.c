/* The first serial port. It has a copy of what is written to the screen. The second is in ports.c.
 */
#include "pc.h"

enum {
    COM1 = 0x3F8,
    COM1_INTERRUPTS = COM1 + 1,
    COM1_FIFO = COM1 + 2,
    COM1_LINE = COM1 + 3,
    COM1_STATUS = COM1 + 5,
    STATUS_CAN_SEND = 0x20,
};

/* Sets 115,200 baud, 8 bits, no parity and 1 stop bit, without interrupts. */
void serial_start(void)
{
    outb(COM1_INTERRUPTS, 0);
    outb(COM1_LINE, 0x80); /* the next two are the speed: 115,200 divided by 1 */
    outb(COM1, 1);
    outb(COM1_INTERRUPTS, 0);
    outb(COM1_LINE, 0x03);
    outb(COM1_FIFO, 0xC7);
}

void hardware_log(uint8_t c)
{
    while ((inb(COM1_STATUS) & STATUS_CAN_SEND) == 0) {
        /* wait */
    }
    outb(COM1, c);
}
