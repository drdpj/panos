/* The Pi's two serial ports.

   The first is on pins 8 and 10 of the row of 40, at 115,200 bits a second. It has a copy of what
   is written to the screen, and what arrives there is typed, so that a Pi needs no screen or
   keyboard. The second is "rs423:". A real Pi has no pins left for it, but QEMU has both. */
#include "../io/io_keyboard.h"
#include "pi.h"

/* The first port. */
enum {
    DATA = SERIAL + 0x00,
    STATUS = SERIAL + 0x18,
    SPEED = SERIAL + 0x24,
    SPEED_PART = SERIAL + 0x28, /* in 64ths */
    LINE = SERIAL + 0x2C,
    CONTROL = SERIAL + 0x30,
    MASK = SERIAL + 0x38,
    NOTHING_ARRIVED = 1u << 4,
    IS_FULL = 1u << 5,
    EIGHT_BITS_QUEUED = 0x70,
    BOTH_WAYS = 0x301,
    CLOCK_NUMBER = 2, /* what the graphics chip calls its clock */
    USUAL_CLOCK = 48000000,
    SPEED_OF_LOG = 115200,
};

/* The second. */
enum {
    SMALL_ENABLE = SMALL_SERIAL + 0x04,
    SMALL_DATA = SMALL_SERIAL + 0x40,
    SMALL_INTERRUPTS = SMALL_SERIAL + 0x44,
    SMALL_LINE = SMALL_SERIAL + 0x4C,
    SMALL_STATUS = SMALL_SERIAL + 0x54,
    SMALL_CONTROL = SMALL_SERIAL + 0x60,
    SMALL_SPEED = SMALL_SERIAL + 0x68,
    SMALL_ARRIVED = 0x01,
    SMALL_CAN_SEND = 0x20,
    SMALL_USUAL_CLOCK = 250000000,
    SMALL_CLOCK_NUMBER = 4,
    USUAL_SPEED = 9600,
};

enum {
    LONGEST_WAIT = 100000, /* microseconds */
    SERIAL_PIN = 14,       /* and the next */
};

void serial_start(void)
{
    uint32_t clock = mailbox_clock(CLOCK_NUMBER);

    clock = clock != 0 ? clock : USUAL_CLOCK;
    const uint32_t speed = clock * 4 / SPEED_OF_LOG; /* in 64ths, for 16 cycles in each bit */

    pi_write(CONTROL, 0);
    pins_set(SERIAL_PIN, SERIAL_PIN + 1, PIN_0);
    pi_write(MASK, 0);
    pi_write(SPEED, speed / 64);
    pi_write(SPEED_PART, speed % 64);
    pi_write(LINE, EIGHT_BITS_QUEUED);
    pi_write(CONTROL, BOTH_WAYS);
    hardware_serial_start(USUAL_SPEED);
}

static void send(uint8_t c)
{
    (void)timer_wait(STATUS, IS_FULL, false, LONGEST_WAIT);
    pi_write(DATA, c);
}

/* A terminal wants both characters for a new line, but the screen's bytes nearly always have the
   first already. */
void hardware_log(uint8_t c)
{
    static uint8_t last;

    if (c == '\n' && last != '\r') {
        send('\r');
    }
    send(c);
    last = c;
}

/* ---- Typing ---- */

/* Takes a character that has arrived at the first port, or returns 0. */
static uint8_t take(void)
{
    return (pi_read(STATUS) & NOTHING_ARRIVED) != 0 ? 0 : (uint8_t)pi_read(DATA);
}

/* A terminal sends three characters for a cursor key: Escape, a bracket and a letter. */
static void type_after_escape(void)
{
    static const uint8_t keys[] = {IO_KEY_UP, IO_KEY_DOWN, IO_KEY_RIGHT, IO_KEY_LEFT};

    timer_delay(200); /* it takes 87 microseconds for the next to arrive */
    if (take() != '[') {
        io_type_escape();
        return;
    }
    timer_delay(200);
    const uint8_t letter = take();
    if (letter >= 'A' && letter < 'A' + sizeof keys) {
        io_type_function(keys[letter - 'A']);
    }
}

void serial_tick(void)
{
    enum {
        ESCAPE = 27,
        DELETE = 127,
    };

    for (uint8_t c = take(); c != 0; c = take()) {
        if (c == ESCAPE) {
            type_after_escape();
        } else if (c == '\b') {
            io_type(DELETE, true);
        } else {
            io_type(c, c == '\r' || c == DELETE);
        }
    }
}

/* ---- For programs ---- */

void hardware_serial_start(uint32_t speed)
{
    static uint32_t clock;

    if (clock == 0) { /* only at the start, as an interrupt may ask for something later */
        clock = mailbox_clock(SMALL_CLOCK_NUMBER);
        clock = clock != 0 ? clock : SMALL_USUAL_CLOCK;
    }
    pi_write(SMALL_ENABLE, 1);
    pi_write(SMALL_CONTROL, 0);
    pi_write(SMALL_INTERRUPTS, 0);
    pi_write(SMALL_LINE, 3); /* 8 bits */
    pi_write(SMALL_SPEED, (clock / 8 / speed) - 1);
    pi_write(SMALL_CONTROL, 3); /* both ways */
}

void hardware_serial_write(uint8_t c)
{
    if (timer_wait(SMALL_STATUS, SMALL_CAN_SEND, true, LONGEST_WAIT)) {
        pi_write(SMALL_DATA, c);
    }
}

bool hardware_serial_read(uint8_t *c)
{
    if ((pi_read(SMALL_STATUS) & SMALL_ARRIVED) == 0) {
        return false;
    }
    *c = (uint8_t)pi_read(SMALL_DATA);
    return true;
}

/* A Pi has no printer port. */
void hardware_print(uint8_t c)
{
    (void)c;
}
