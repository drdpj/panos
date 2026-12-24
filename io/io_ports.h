/* The BBC Micro's printer and serial ports, and where characters go. (io_ports.c) */
#ifndef IO_PORTS_H
#define IO_PORTS_H

#include "io_processor.h"

/* Sends a character to the printer, unless it is one that the printer isn't sent. */
void io_print(uint8_t c);
/* The same after VDU 1, which sends any character. */
void io_print_always(uint8_t c);

/* Writes a character wherever OS_BYTE 3 has said: the screen, the printer and the serial port. */
void io_write_character(uint8_t c);

/* The clock's interrupt calls this, to take what has arrived at the serial port. */
void io_ports_tick(void);

/* The calls of OS_BYTE about these. Returns false for any other. */
bool io_ports_byte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry);

#endif
