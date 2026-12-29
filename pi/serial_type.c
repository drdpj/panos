/* Types what arrives at the first serial port, so that a Pi needs no screen or keyboard. */
#include "../io/io_keyboard.h"
#include "pi.h"

/* A terminal sends three characters for a cursor key: Escape, a bracket and a letter. */
static void type_after_escape(void)
{
    static const uint8_t keys[] = {IO_KEY_UP, IO_KEY_DOWN, IO_KEY_RIGHT, IO_KEY_LEFT};

    timer_delay(200); /* it takes 87 microseconds for the next to arrive */
    if (serial_take() != '[') {
        io_type_escape();
        return;
    }
    timer_delay(200);
    const uint8_t letter = serial_take();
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

    for (uint8_t c = serial_take(); c != 0; c = serial_take()) {
        if (c == ESCAPE) {
            type_after_escape();
        } else if (c == '\b') {
            io_type(DELETE, true);
        } else {
            io_type(c, c == '\r' || c == DELETE);
        }
    }
}
