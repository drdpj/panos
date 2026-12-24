/* The BBC Micro's keyboard: the buffer, Escape, and what Shift and Ctrl do to the keys that aren't
   characters. */
#include "io_keyboard.h"
#include "../panos/handler.h"

enum {
    ESCAPE = 27,
    KEYBOARD_BUFFER = 0, /* its number in an event */
    EMERGENCY = 2,       /* the reason in the event that Edit's emergency key makes */
};

bool (*io_event)(uint32_t event, uint32_t x, uint32_t y);
void (*io_waiting)(void);
volatile bool io_escape_pressed;

/* Returns whether anything wants the event. */
static bool tell(uint32_t event, uint32_t x, uint32_t y)
{
    return io_event && io_event(event, x, y);
}

/* ---- The buffer ---- */

/* Characters that are waiting to be read. The interrupt puts them in, so one place is always left
   empty to tell a full buffer from an empty one. */
static volatile uint8_t buffer[32];
static volatile unsigned next_in;
static volatile unsigned next_out;

/* If the buffer is full, the key is lost. */
static void insert(uint8_t key)
{
    unsigned after = (next_in + 1) % sizeof buffer;

    (void)tell(EVENT_KEY, KEYBOARD_BUFFER, key);

    if (after != next_out) {
        buffer[next_in] = key;
        next_in = after;
    }
}

uint32_t io_count_keys(void)
{
    return (next_in + sizeof buffer - next_out) % sizeof buffer;
}

/* Takes the next character, or returns -1 if there is none. Keys that aren't characters now are
   passed over. */
int32_t io_take_key(void)
{
    int32_t c = -1;

    while (c < 0 && next_in != next_out) {
        c = io_key_read(buffer[next_out]);
        next_out = (next_out + 1) % sizeof buffer;
    }
    return c;
}

void io_flush_keys(void)
{
    next_out = next_in;
}

/* ---- Keys ---- */

void io_hold(bool shift, bool control, bool capitals)
{
    uint8_t status = IO_SHIFT_LOCK_OFF;

    status |= shift ? IO_SHIFT : 0;
    status |= control ? IO_CONTROL : 0;
    status |= capitals ? 0 : IO_CAPS_LOCK_OFF;
    io_set_variable(IO_KEYBOARD_STATUS, status);
}

/* Puts a key in the buffer. If Edit's code is running, it has it first. */
static void add_key(uint8_t key, bool own_key)
{
    if (io_edit_is_running()) {
        const int32_t changed = io_edit_key(key, io_variable(IO_KEYBOARD_STATUS), own_key);

        if (changed < 0) {
            (void)tell(EVENT_TIMER, EMERGENCY, key);
            return;
        }
        key = (uint8_t)changed;
    }
    insert(key);
}

void io_type(uint8_t c, bool own_key)
{
    add_key(c == '\t' ? io_tab_key(io_variable(IO_KEYBOARD_STATUS)) : c, own_key);
}

void io_type_function(uint8_t key)
{
    const uint8_t status = io_variable(IO_KEYBOARD_STATUS);

    key |= (status & IO_SHIFT) != 0 ? IO_KEY_SHIFTED : 0;
    key |= (status & IO_CONTROL) != 0 ? IO_KEY_CONTROLLED : 0;
    add_key(key, true);
}

/* Escape is not a character, unless a program has asked for that. It is an event, if the program
   wants one. If not, it sets a flag. */
void io_type_escape(void)
{
    if (io_variable(IO_ESCAPE_IS_CHARACTER) != 0) {
        add_key(ESCAPE, true);
    } else if (!tell(EVENT_ESCAPE, 0, 0)) {
        io_escape_pressed = true;
    }
}
