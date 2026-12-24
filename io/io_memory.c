/* The I/O processor's memory, and the variables of its operating system. */
#include "io_processor.h"

enum {
    MEMORY_SIZE = 0x10000,
    HIGH_HALF = 0xFFFF, /* of an address that is in the I/O processor */
    USER_VECTOR = 0x200,
    USER_VECTOR_AT_START = 0xE310,
    VARIABLES = 0x190, /* where variable 0 would be */
    BAD_COMMAND = 254, /* an error of the BBC Micro */
};

static uint8_t memory[MEMORY_SIZE];

/* ---- Memory ---- */

uint8_t *io_find(address_t address, uint32_t length)
{
    const uint32_t start = address & 0xFFFF;

    if (address >> 16 != HIGH_HALF || length > MEMORY_SIZE - start) {
        return 0;
    }
    return &memory[start];
}

uint8_t io_read(uint32_t address)
{
    const uint8_t *found = io_find(address, 1);

    return found ? *found : 0;
}

void io_write(uint32_t address, uint8_t value)
{
    uint8_t *found = io_find(address, 1);

    if (found) {
        *found = value;
    }
}

/* ---- Variables ---- */

uint8_t io_variable(uint32_t number)
{
    return memory[VARIABLES + number];
}

void io_set_variable(uint32_t number, uint8_t value)
{
    memory[VARIABLES + number] = value;
}

/* The new value is the old one AND y, EOR x. So with y as 0, x is the new value, and with y as 255
   and x as 0, nothing changes. */
void io_change_variable(uint32_t number, uint32_t *x, uint32_t *y)
{
    const uint8_t old = io_variable(number);

    io_set_variable(number, (uint8_t)((old & *y) ^ *x));
    *x = old;
    *y = io_variable(number + 1);
}

void io_start(void)
{
    static const struct {
        uint8_t number;
        uint8_t value;
    } values[] = {
        {166, 0x90}, /* where the variables are, in two bytes */
        {167, 0x01},
        {IO_KEYBOARD_STATUS, IO_CAPS_LOCK_OFF | IO_SHIFT_LOCK_OFF},
        {IO_TAB_KEY, '\t'},
        {220, 27}, /* the character that is Escape */
        {IO_KEYS_C0, 0x01},
        {IO_KEYS_C0 + 1, 0xD0},
        {IO_KEYS_C0 + 2, 0xE0},
        {IO_KEYS_C0 + 3, 0xF0},
        {IO_KEYS_80, 0x01},
        {IO_KEYS_80 + 1, 0x80},
        {IO_KEYS_80 + 2, 0x90},
        {234, 0xFF}, /* there is a second processor */
        {IO_PRINTER, 1},
        /* DIFFERENT: on the BBC Micro this is a line feed, as its printers moved the paper for each
           return. Printers now don't. */
        {IO_NOT_PRINTED, 0},
        {255, 0xFF},
    };

    for (uint32_t i = 0; i < sizeof values / sizeof *values; i++) {
        io_set_variable(values[i].number, values[i].value);
    }
    memory[USER_VECTOR] = USER_VECTOR_AT_START & 0xFF;
    memory[USER_VECTOR + 1] = USER_VECTOR_AT_START >> 8;
}

/* ---- Code ---- */

result_t io_run_code(void)
{
    const uint32_t vector = (uint32_t)memory[USER_VECTOR + 1] << 8 | memory[USER_VECTOR];

    if (!io_edit_is_code(&memory[vector])) {
        return PANOS_ERROR(FACILITY_BBC, BAD_COMMAND);
    }
    io_edit_start();
    return 0;
}
