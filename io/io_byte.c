/* OS_BYTE: many small calls, by number. Each does what it does on the BBC Micro, as far as Panos
   and its programs can tell. */
#include "../panos/machine.h"
#include "io_calls.h"
#include "io_keyboard.h"
#include "io_picture.h"
#include "io_ports.h"
#include "io_screen.h"

/* The calls that are here, besides those that change a variable. */
enum {
    OSBYTE_VERSION = 0,
    OSBYTE_SET_CURSOR_KEYS = 4,
    OSBYTE_FLUSH = 15,
    OSBYTE_FLUSH_BUFFER = 21,
    OSBYTE_WAIT_FOR_FRAME = 19,
    OSBYTE_ROOM_FOR_SHAPES = 20,
    OSBYTE_VDU_STATUS = 117,
    OSBYTE_ACKNOWLEDGE_ESCAPE = 126,
    OSBYTE_COUNT_BUFFER = 128,
    OSBYTE_READ_KEY = 129,
    OSBYTE_CURSOR_POSITION = 134,
    OSBYTE_CHARACTER_AND_MODE = 135,
    OSBYTE_RUN_CODE = 136,
    OSBYTE_READ_VDU_VARIABLES = 160,
};

enum {
    ESCAPE = 27,
    KEYBOARD_BUFFER = 255, /* to be counted. To be flushed it is 0 */
    TIMED_OUT = 255,
    MOS_1_2 = 1,
};

/* ---- Keys ---- */

/* Takes a character from the keyboard, or returns -1 if there is none. The keyboard's interrupt
   must not happen while the buffer is changing. */
static int32_t take_key(void)
{
    hardware_hold_interrupts();
    const int32_t c = io_take_key();
    hardware_allow_interrupts();
    return c;
}

/* Waits for a key, for up to *x + 256 * *y hundredths of a second. Sets *x to its character. If
   there is none, sets *carry, and *y says whether that was because of Escape or the time. */
static void read_key(uint32_t *x, uint32_t *y, uint32_t *carry)
{
    const uint32_t start = hardware_ticks();
    uint32_t longest = (*y * 256) + *x;

    for (;;) {
        if (io_escape_pressed) {
            *carry = 1;
            *y = ESCAPE;
            return;
        }

        const int32_t c = take_key();
        if (c >= 0) {
            *x = (uint32_t)c;
            *y = 0;
            return;
        }
        if (hardware_ticks() - start >= longest) {
            *carry = 1;
            *y = TIMED_OUT;
            return;
        }
        if (io_waiting) {
            io_waiting();
        }
        hardware_wait();
    }
}

/* Clears an escape condition, and what was typed before it. Sets *x to 255 if there was one. */
static void acknowledge_escape(uint32_t *x)
{
    *x = io_escape_pressed ? 255 : 0;
    if (io_escape_pressed) {
        io_flush_keys();
        io_escape_pressed = false;
    }
}

/* ---- The calls ---- */

/* Those that are about the keyboard. Returns false for any other. */
static bool keyboard_call(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry)
{
    switch (a) {
    case OSBYTE_SET_CURSOR_KEYS:
        *y = 0;
        io_change_variable(IO_CURSOR_KEYS, x, y);
        return true;
    case OSBYTE_FLUSH:
        io_flush_keys();
        return true;
    case OSBYTE_FLUSH_BUFFER:
        if (*x == 0) {
            io_flush_keys();
        }
        return true;
    case OSBYTE_ACKNOWLEDGE_ESCAPE:
        acknowledge_escape(x);
        return true;
    case OSBYTE_COUNT_BUFFER:
        *x = *x == KEYBOARD_BUFFER ? io_count_keys() : 0;
        *y = 0;
        return true;
    case OSBYTE_READ_KEY:
        if (*y < 128) {
            read_key(x, y, carry);
        } else { /* is one key down? This can't tell */
            *x = 0;
            *y = 0;
        }
        return true;
    default:
        return false;
    }
}

/* Those that are about the screen. Returns false for any other. */
static bool screen_call(uint32_t a, uint32_t *x, uint32_t *y)
{
    const uint32_t variable = *x;

    switch (a) {
    case OSBYTE_WAIT_FOR_FRAME:
        io_vdu_wait();
        return true;
    case OSBYTE_ROOM_FOR_SHAPES:
        shape_make_room(variable);
        return true;
    case OSBYTE_VDU_STATUS:
        *x = io_vdu_status();
        return true;
    case OSBYTE_CURSOR_POSITION:
        screen_cursor(x, y);
        return true;
    case OSBYTE_CHARACTER_AND_MODE:
        *x = screen_character();
        *y = io_vdu_mode();
        return true;
    case OSBYTE_READ_VDU_VARIABLES:
        *x = io_vdu_variable(variable);
        *y = io_vdu_variable(variable + 1);
        return true;
    default:
        return false;
    }
}

/* ---- The call ---- */

result_t io_byte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry)
{
    *carry = 0;
    *x &= 255;
    *y &= 255;
    if (io_ports_byte(a, x, y, carry) || keyboard_call(a, x, y, carry) || screen_call(a, x, y)) {
        return 0;
    }
    if (a == OSBYTE_RUN_CODE) {
        return io_run_code();
    }
    if (a >= IO_FIRST_VARIABLE) {
        io_set_variable(IO_VDU_QUEUE, io_vdu_queue());
        io_change_variable(a, x, y);
    } else if (a == OSBYTE_VERSION && *x != 0) {
        *x = MOS_1_2;
    } else {
        *x = 255; /* the BBC Micro's answer to a call that it doesn't know */
    }
    return 0;
}
