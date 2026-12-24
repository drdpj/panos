/* The BBC Micro's printer and serial ports, and where characters go. */
#include "io_ports.h"
#include "../hardware/hardware.h"
#include "io_keyboard.h"
#include "io_screen.h"
#include "io_sound.h"

enum {
    OSBYTE_SET_INPUT = 2,
    OSBYTE_SET_OUTPUT = 3,
    OSBYTE_SET_PRINTER = 5,
    OSBYTE_SET_IGNORED = 6, /* the character that the printer isn't sent */
    OSBYTE_SET_SPEED_IN = 7,
    OSBYTE_SET_SPEED_OUT = 8,
    OSBYTE_FLUSH_ALL = 15,
    OSBYTE_FLUSH_BUFFER = 21,
    OSBYTE_COUNT_BUFFER = 128,
    OSBYTE_READ_BUFFER = 145,
};

/* The bits that say where characters go. */
enum {
    TO_SERIAL = 0x01,
    NOT_TO_SCREEN = 0x02,
    NOT_TO_PRINTER = 0x04,
    TO_PRINTER = 0x08,             /* even without VDU 2 */
    TO_PRINTER_AFTER_VDU_1 = 0x40, /* and nothing else */
};

/* Where characters come from, and the kinds of printer. */
enum {
    INPUT_KEYBOARD = 0,
    INPUT_SERIAL = 1,
    PRINTER_NONE = 0,
    PRINTER_SERIAL = 2,
};

/* The serial port's buffer for what arrives. Its number to be flushed, and to be counted. */
enum {
    BUFFER_SERIAL = 1,
    COUNT_SERIAL = 254,
    BUFFER_SIZE = 256,
    FREE_IN_OUTPUT =
        63, /* what a program is told about the buffers for output. They are never full */
    COUNT_FIRST_OUTPUT = 252, /* the printer, and 253 is the serial port */
    COUNT_FIRST_SOUND = 248,  /* channel 3, and so on up to channel 0 */
    BUFFER_FIRST_SOUND = 4,   /* channel 0 */
    SOUND_COUNT = 4,
};

static uint32_t destination;
static uint32_t source; /* 0 for the keyboard, 1 for the serial port, 2 for both */

static uint8_t arrived[BUFFER_SIZE];
static volatile uint32_t next_in;
static volatile uint32_t next_out;

/* ---- The serial port ---- */

static uint32_t count_arrived(void)
{
    return (next_in + BUFFER_SIZE - next_out) % BUFFER_SIZE;
}

/* If characters are to come from the port and not the keyboard, they are typed. */
void io_ports_tick(void)
{
    uint8_t c;

    while (source != INPUT_KEYBOARD && count_arrived() < BUFFER_SIZE - 1 &&
           hardware_serial_read(&c)) {
        if (source == INPUT_SERIAL) {
            io_type(c, true);
        } else {
            arrived[next_in] = c;
            next_in = (next_in + 1) % BUFFER_SIZE;
        }
    }
}

static void set_speed(uint32_t code)
{
    static const uint32_t speeds[] = {9600, 75, 150, 300, 1200, 2400, 4800, 9600, 19200};

    if (code < sizeof speeds / sizeof *speeds) {
        hardware_serial_start(speeds[code]);
    }
}

static void read_arrived(uint32_t *x, uint32_t *y, uint32_t *carry)
{
    if (next_out == next_in) {
        *carry = 1;
        return;
    }
    *x = arrived[next_out];
    *y = arrived[next_out];
    next_out = (next_out + 1) % BUFFER_SIZE;
}

/* ---- The printer ---- */

void io_print_always(uint8_t c)
{
    const uint8_t kind = io_variable(IO_PRINTER);

    if ((destination & NOT_TO_PRINTER) != 0 || kind == PRINTER_NONE) {
        return;
    }
    if (kind == PRINTER_SERIAL) {
        hardware_serial_write(c);
    } else {
        hardware_print(c);
    }
}

void io_print(uint8_t c)
{
    if ((destination & TO_PRINTER_AFTER_VDU_1) == 0 && c != io_variable(IO_NOT_PRINTED)) {
        io_print_always(c);
    }
}

/* ---- Writing ---- */

static bool screen_prints; /* the screen's drivers want the last character printed, after VDU 2 */

static void write_to_screen(uint8_t c)
{
    screen_prints = io_vdu_write(c);
}

void io_write_character(uint8_t c)
{
    hardware_log(c);
    screen_prints = false;
    if ((destination & NOT_TO_SCREEN) == 0) {
        if (io_edit_is_running()) {
            io_edit_write(c, write_to_screen);
        } else {
            write_to_screen(c);
        }
    }
    if (screen_prints || (destination & TO_PRINTER) != 0) {
        io_print(c);
    }
    if ((destination & TO_SERIAL) != 0) {
        hardware_serial_write(c);
    }
}

/* ---- OS_BYTE ---- */

static void exchange(uint32_t *variable, uint32_t *x)
{
    const uint32_t old = *variable;

    *variable = *x;
    *x = old;
}

/* Empties a buffer. Returns false if it is another's. */
static bool flush(uint32_t buffer)
{
    if (buffer == BUFFER_SERIAL) {
        next_out = next_in;
    } else if (buffer >= BUFFER_FIRST_SOUND && buffer < BUFFER_FIRST_SOUND + SOUND_COUNT) {
        io_sound_flush(buffer - BUFFER_FIRST_SOUND);
    } else {
        return false;
    }
    return true;
}

/* With 0 this is every buffer, and with 1 only those for input. */
static void flush_all(uint32_t only_input)
{
    (void)flush(BUFFER_SERIAL);
    for (uint32_t i = 0; i < SOUND_COUNT && only_input == 0; i++) {
        (void)flush(BUFFER_FIRST_SOUND + i);
    }
}

/* Sets a variable, and gives the old one. */
static void set_variable(uint32_t number, uint32_t *x, uint32_t *y)
{
    *y = 0;
    io_change_variable(number, x, y);
}

/* Returns false if the call is for another buffer. */
static bool count_buffer(uint32_t *x, uint32_t *y)
{
    if (*x == COUNT_SERIAL) {
        *x = count_arrived();
    } else if (*x == COUNT_FIRST_OUTPUT || *x == COUNT_FIRST_OUTPUT + 1) {
        *x = FREE_IN_OUTPUT;
    } else if (*x >= COUNT_FIRST_SOUND && *x < COUNT_FIRST_OUTPUT) {
        *x = io_sound_room(COUNT_FIRST_OUTPUT - 1 - *x);
    } else {
        return false;
    }
    *y = 0;
    return true;
}

bool io_ports_byte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry)
{
    switch (a) {
    case OSBYTE_SET_INPUT:
        exchange(&source, x);
        return true;
    case OSBYTE_SET_OUTPUT:
        exchange(&destination, x);
        return true;
    case OSBYTE_SET_PRINTER:
        set_variable(IO_PRINTER, x, y);
        return true;
    case OSBYTE_SET_IGNORED:
        set_variable(IO_NOT_PRINTED, x, y);
        return true;
    case OSBYTE_SET_SPEED_IN:
    case OSBYTE_SET_SPEED_OUT:
        set_speed(*x);
        return true;
    case OSBYTE_FLUSH_ALL:
        flush_all(*x);
        return false; /* the keyboard has a buffer too */
    case OSBYTE_FLUSH_BUFFER:
        return flush(*x);
    case OSBYTE_COUNT_BUFFER:
        return count_buffer(x, y);
    case OSBYTE_READ_BUFFER:
        if (*x != BUFFER_SERIAL) {
            return false;
        }
        read_arrived(x, y, carry);
        return true;
    default:
        return false;
    }
}
