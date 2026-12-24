/* Panos on an ordinary computer, as an ordinary program. This is the hardware layer for that:
   hardware/hardware.h says what each procedure does. So all of Panos is here, with the interpreter,
   the I/O processor and the discs, and only the machine is missing.

   What would be on the screen goes to the standard output, as text. The standard input is what is
   typed. The clock doesn't go, so that the results are always the same.

   usage: run_tool IMAGE [OPTIONS]    IMAGE is a disc. system/system.c says what the options are */
#include "../../hardware/hardware.h"
#include "../../io/io_keyboard.h"
#include "../../panos/machine.h"
#include "../disc/image.h"
#include <stdio.h>
#include <stdlib.h>

enum {
    MEMORY_SIZE = 16 * 1024 * 1024,
};

static uint8_t memory[MEMORY_SIZE] __attribute__((aligned(16)));
uint8_t *Machine_Base = memory;
const char hardware_name[] = "an ordinary computer";

/* ---- The screen ---- */

uint8_t *hardware_picture(void)
{
    return NULL;
}

void hardware_set_colour(uint8_t number, uint8_t red, uint8_t green, uint8_t blue)
{
    (void)number;
    (void)red;
    (void)green;
    (void)blue;
}

static struct cell cells[HARDWARE_MOST_ROWS][HARDWARE_COLUMNS];

void hardware_set_cell(uint32_t x, uint32_t y, struct cell cell)
{
    cells[y][x] = cell;
}

struct cell hardware_get_cell(uint32_t x, uint32_t y)
{
    return cells[y][x];
}

void hardware_set_rows(uint32_t rows)
{
    (void)rows;
}

void hardware_place_cursor(uint32_t x, uint32_t y)
{
    (void)x;
    (void)y;
}

void hardware_show_cursor(bool on)
{
    (void)on;
}

void hardware_define_character(uint8_t c, const uint8_t *shape)
{
    (void)c;
    (void)shape;
}

/* How many bytes follow a control code of the BBC Micro. */
static uint32_t bytes_after(uint8_t code)
{
    static const uint8_t counts[' '] = {
        [1] = 1,  [17] = 1, [18] = 2, [19] = 5, [22] = 1, [23] = 9,
        [24] = 8, [25] = 5, [28] = 4, [29] = 4, [31] = 2,
    };

    return code < ' ' ? counts[code] : 0;
}

/* Writes only text. What clears the screen becomes a form feed, and other control codes go, with
   the bytes after them. */
void hardware_log(uint8_t c)
{
    enum {
        CLEAR = 12,
        MODE = 22,
        DELETE = 127,
    };

    static uint32_t left; /* of the bytes after a code */

    if (left > 0) {
        left--;
        return;
    }
    left = bytes_after(c);
    if (c == CLEAR || c == MODE) {
        (void)putchar('\f');
    } else if (c == '\n' || (c >= ' ' && c < DELETE)) {
        (void)putchar(c);
    }
}

void hardware_print(uint8_t c)
{
    (void)c;
}

void hardware_serial_start(uint32_t speed)
{
    (void)speed;
}

void hardware_serial_write(uint8_t c)
{
    (void)c;
}

bool hardware_serial_read(uint8_t *c)
{
    (void)c;
    return false;
}

void hardware_play(uint32_t frequency)
{
    (void)frequency;
}

/* ---- Time ---- */

uint32_t hardware_ticks(void)
{
    return 0;
}

/* It is always the same time, in 1986. */
void hardware_read_date(struct date *date)
{
    const struct date fixed = {
        .year = 86, .month = 6, .day = 26, .hour = 22, .minute = 59, .second = 37};

    *date = fixed;
}

/* ---- Keys ---- */

void hardware_hold_interrupts(void)
{
}

void hardware_allow_interrupts(void)
{
}

/* Takes a character from the input. When there are no more, nobody can type, so this ends. The disc
   is good, whatever a program was doing. */
void hardware_wait(void)
{
    const int c = getchar();

    if (c == EOF) {
        exit(image_close() ? EXIT_SUCCESS : EXIT_FAILURE);
    }
    io_type(c == '\n' ? '\r' : (uint8_t)c, true);
}

/* ---- The rest ---- */

static struct block_device disc;
static bool has_disc;

struct block_device *hardware_find_disc(uint32_t number)
{
    return number == 0 && has_disc ? &disc : 0;
}

void hardware_stop(void)
{
    (void)printf("\nPanos has stopped\n");
    exit(EXIT_FAILURE);
}

/* This machine can't tell Panos when the processor finds something wrong. */
void hardware_fail(void)
{
}

/* The compiler needn't keep what this would look at. */
bool hardware_find_caller(struct environment *place, const void *frame, uint32_t count)
{
    (void)place;
    (void)frame;
    (void)count;
    return false;
}

void hardware_end_tests(bool passed)
{
    exit(passed ? EXIT_SUCCESS : EXIT_FAILURE);
}

int main(int count, char **arguments)
{
    if (count >= 2) {
        has_disc = image_open(arguments[1], &disc);
    }
    if (!has_disc) {
        (void)fprintf(stderr, "usage: run_tool IMAGE [OPTIONS]\n");
        return EXIT_FAILURE;
    }
    system_start(count >= 3 ? arguments[2] : "");
}
