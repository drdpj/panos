/* Runs the VDU drivers in io/ as an ordinary program, for tests/real/screen_both.py. There is a
   hardware layer here for them alone.

   INPUT is batches. Each is a point as OS_WORD 9 wants it (4 bytes), how many bytes to
   write (2), and those bytes. After each, this writes to
   OUTPUT:

   the mode, the result of OS_WORD 9 and of OS_BYTE 135 (a byte each), OS_BYTE 160's first 40 bytes,
   a sum of the machine's two pictures (4), and the dots: 256 lines of them, or 25 lines of 40
   characters in MODE 7.

   There are two pictures as some colours flash, and so does some teletext. Neither has the cursor.

   usage: screen_tool INPUT OUTPUT [FOLDER]    With a folder, the pictures of each batch go there
   too, as picture_0.bin and so on: 3 bytes for each dot, blue, green and red. */
#include "../../io/io_calls.h"
#include "../../io/io_picture.h"
#include "../../io/io_screen.h"
#include "../../panos/machine.h"
#include <stdio.h>
#include <stdlib.h>

enum {
    POINT_SIZE = 4,
    COUNT_SIZE = 2,
    VARIABLE_COUNT = 40,
    COLOUR_COUNT = 256,
    PICTURE_COUNT = 2,
    PARTS = 3, /* of a colour */
};

/* ---- The hardware ---- */

static uint8_t picture[HARDWARE_PICTURE_HEIGHT * HARDWARE_PICTURE_WIDTH];
static uint8_t colours[COLOUR_COUNT][PARTS]; /* blue, green and red */
static struct cell cells[HARDWARE_MOST_ROWS][HARDWARE_COLUMNS];
static uint32_t ticks;

uint8_t *hardware_picture(void)
{
    return picture;
}

void hardware_set_colour(uint8_t number, uint8_t red, uint8_t green, uint8_t blue)
{
    colours[number][0] = blue;
    colours[number][1] = green;
    colours[number][2] = red;
}

void hardware_set_cell(uint32_t x, uint32_t y, struct cell cell)
{
    cells[y][x] = cell;
}

struct cell hardware_get_cell(uint32_t x, uint32_t y)
{
    return cells[y][x];
}

uint32_t hardware_ticks(void)
{
    return ticks;
}

/* The rest do nothing. */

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

void hardware_log(uint8_t c)
{
    (void)c;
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

void hardware_hold_interrupts(void)
{
}

void hardware_allow_interrupts(void)
{
}

void hardware_wait(void)
{
}

void Machine_ReadClock(struct time_stamp *time)
{
    time->low = 0;
    time->high = 0;
}

void Machine_SetClock(const struct time_stamp *time)
{
    (void)time;
}

/* ---- Batches ---- */

static FILE *input;
static FILE *output;

static FILE *open_file(const char *name, const char *mode)
{
    FILE *file = fopen(name, mode);

    if (!file) {
        exit(EXIT_FAILURE);
    }
    return file;
}

static void write_bytes(const void *bytes, size_t count, FILE *file)
{
    if (fwrite(bytes, 1, count, file) != count) {
        exit(EXIT_FAILURE);
    }
}

static uint8_t call_byte(uint32_t a, uint32_t x)
{
    uint32_t y = 0;
    uint32_t carry;

    (void)io_byte(a, &x, &y, &carry);
    return (uint8_t)x;
}

static void write_dots(void)
{
    if (picture_mode->is_teletext) {
        for (uint32_t row = 0; row < picture_mode->rows; row++) {
            for (uint32_t column = 0; column < picture_mode->columns; column++) {
                const uint8_t c = teletext_get(column, row);

                write_bytes(&c, 1, output);
            }
        }
        return;
    }
    for (uint32_t y = 0; y < PICTURE_HEIGHT; y++) {
        for (uint32_t x = 0; x < picture_mode->width; x++) {
            const uint8_t dot = picture_dot(x, y);

            write_bytes(&dot, 1, output);
        }
    }
}

/* Has the machine show each picture, and returns their sum, by the FNV-1a rule. They go to the file
   as well, unless that is null. */
static uint32_t show_pictures(FILE *file)
{
    /* When flashing colours are the first of the two and teletext is seen, and the opposite. */
    static const uint32_t times[PICTURE_COUNT] = {48, 150};

    uint32_t sum = 2166136261u;

    show_cursor(false);
    for (uint32_t i = 0; i < PICTURE_COUNT; i++) {
        ticks = times[i];
        io_vdu_refresh();
        for (uint32_t dot = 0; dot < sizeof picture; dot++) {
            const uint8_t *colour = colours[picture[dot]];

            for (uint32_t part = 0; part < PARTS; part++) {
                sum = (sum ^ colour[part]) * 16777619u;
            }
            if (file) {
                write_bytes(colour, PARTS, file);
            }
        }
    }
    return sum;
}

static uint32_t write_pictures(const char *folder, uint32_t number)
{
    char name[FILENAME_MAX];

    if (!folder) {
        return show_pictures(0);
    }
    (void)snprintf(name, sizeof name, "%s/picture_%u.bin", folder, (unsigned)number);
    FILE *file = open_file(name, "wb");
    const uint32_t sum = show_pictures(file);
    (void)fclose(file);
    return sum;
}

static void write_results(uint8_t *point_block, const char *folder, uint32_t number)
{
    uint8_t results[3];

    results[0] = io_vdu_mode();
    results[2] = call_byte(135, 0);
    (void)io_word(9, point_block);
    results[1] = point_block[POINT_SIZE];
    write_bytes(results, sizeof results, output);
    for (uint32_t i = 0; i < VARIABLE_COUNT; i++) {
        const uint8_t variable = call_byte(160, i);

        write_bytes(&variable, 1, output);
    }
    const uint32_t sum = write_pictures(folder, number);
    write_bytes(&sum, sizeof sum, output);
    write_dots();
}

int main(int count, char **arguments)
{
    uint8_t start[POINT_SIZE + COUNT_SIZE];

    if (count < 3) {
        (void)fprintf(stderr, "usage: screen_tool INPUT OUTPUT [FOLDER]\n");
        return EXIT_FAILURE;
    }
    input = open_file(arguments[1], "rb");
    output = open_file(arguments[2], "wb");
    io_vdu_start();
    for (uint32_t batch = 0; fread(start, 1, sizeof start, input) == sizeof start; batch++) {
        const uint32_t size = start[POINT_SIZE] | (uint32_t)start[POINT_SIZE + 1] << 8;

        for (uint32_t i = 0; i < size; i++) {
            io_vdu_write((uint8_t)fgetc(input));
        }
        write_results(start, count > 3 ? arguments[3] : 0, batch);
    }
    (void)fclose(output);
    return EXIT_SUCCESS;
}
