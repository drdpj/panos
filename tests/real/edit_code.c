/* Writes what io/io_edit.c makes of every key and character, for edit_code.py. */
#include "../../io/io_processor.h"
#include <stdio.h>

static void write_character(uint8_t c)
{
    (void)printf(" %02x", c);
}

static void write_keys(void)
{
    static const uint8_t statuses[] = {0x20, 0x28, 0x60, 0x68}; /* Shift Lock is off */

    for (uint32_t held = 0; held < 4; held++) {
        for (uint32_t key = 0; key < 256; key++) {
            for (uint32_t own = 0; own < 2; own++) {
                (void)printf("%d\n", (int)io_edit_key((uint8_t)key, statuses[held], own != 0));
            }
        }
    }
}

/* Each character, by itself and after a VDU 127. */
static void write_characters(void)
{
    for (uint32_t c = 0; c < 256; c++) {
        (void)printf("write");
        if (c != 127) {
            io_edit_write((uint8_t)c, write_character);
        }
        io_edit_write(127, write_character);
        io_edit_write((uint8_t)c, write_character);
        (void)printf("\n");
    }
}

int main(void)
{
    io_start();
    io_edit_start();
    for (uint32_t number = 166; number < 256; number++) {
        (void)printf("variable %u %u\n", (unsigned)number, io_variable(number));
    }
    write_keys();
    write_characters();
    return 0;
}
