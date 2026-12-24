/* The machine, and the modules that aren't converted yet, for the recorded calls of IO.
   io_original.py puts the same in place of Acorn's. Each records what it is given. */
#include "../panos/port_devices.h"
#include "calls.h"

enum {
    OSBYTE_SET_OUTPUT = 3,
    OSBYTE_ACKNOWLEDGE_ESCAPE = 126,
    OSBYTE_COUNT_BUFFER = 128,
    OSBYTE_READ_KEY = 129,
    OSBYTE_READ_BUFFER = 145,
    OSBYTE_READ_VDU_VARIABLES = 160,
    ESCAPE = 27,
    FILE_BAD_NAME = 40,
};

static const char *keys;
static uint32_t key_count;
static uint32_t output;
static uint32_t port_reads;

/* ---- The machine ---- */

/* A session begins. IO's variables are 0, as when Panos is loaded. */
void calls_start_io(void)
{
    io_environment = 0;
    io_null_stream = 0;
    io_input = 0;
    io_output = 0;
    io_control = 0;
    io_error = 0;
    key_count = 0;
    output = 0;
    port_reads = 0;
    printer_is_added = false;
}

void calls_set_keys(const char *new_keys, uint32_t count)
{
    keys = new_keys;
    key_count = count;
}

/* Gives the next key. After the last there is only Escape. */
static void read_key(uint32_t *x, uint32_t *y, uint32_t *carry)
{
    uint8_t key = ESCAPE;

    if (key_count != 0) {
        key = (uint8_t)*keys;
        keys++;
        key_count--;
    }
    *carry = key == ESCAPE;
    *y = key == ESCAPE ? ESCAPE : 0;
    *x = key;
}

/* The serial port has nothing at every third call, and then the next letter. port_original.py does
   the same. */
static void read_port(uint32_t *y, uint32_t *carry)
{
    port_reads++;
    *carry = port_reads % 3 == 0;
    *y = 'A' + (port_reads % 26);
}

result_t calls_byte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry)
{
    uint32_t old_output = output;

    *carry = 0;
    if (a == OSBYTE_READ_KEY) {
        read_key(x, y, carry);
        return 0;
    }
    if (a == OSBYTE_ACKNOWLEDGE_ESCAPE) {
        return 0;
    }
    calls_write('B');
    calls_write((uint8_t)a);
    calls_write((uint8_t)*x);
    switch (a) {
    case OSBYTE_SET_OUTPUT:
        output = *x;
        *x = old_output;
        break;
    case OSBYTE_READ_BUFFER:
        read_port(y, carry);
        break;
    case OSBYTE_COUNT_BUFFER:
        *x = 5;
        break;
    case OSBYTE_READ_VDU_VARIABLES:
        *x = 23;
        *y = 79;
        break;
    default:
        break;
    }
    return 0;
}

/* ---- Other modules ---- */

static void record_text(const char *text, uint32_t count)
{
    uint32_t length = String_LengthC(text, count);

    for (uint32_t i = 0; i < length; i++) {
        calls_write((uint8_t)text[i]);
    }
    calls_write('|');
}

result_t calls_check_name(const char *name, uint32_t count, bool logical)
{
    uint32_t index = 0;

    calls_write('N');
    calls_write(logical);
    record_text(name, count);
    return String_FindC(name, count, '?', &index) ? PANOS_ERROR(FACILITY_FILE, FILE_BAD_NAME) : 0;
}
