/* A copy of the text on the screen. The Pi always has a picture, so nobody sees this, but Panos
   asks what is on the screen, and tests/typist.py reads it. It is like the one in x86/video.c. */
#include "pi.h"

/* The pound sign's codes. */
enum {
    BBC_POUND = 96,
    PC_POUND = 156,
};

/* The PC's numbers for the BBC Micro's colours, as typist.py expects. Each is its own opposite. */
static const uint8_t pc_colours[8] = {0, 4, 2, 6, 1, 5, 3, 7};

struct text_copy {
    uint16_t cells[HARDWARE_MOST_ROWS * HARDWARE_COLUMNS];
    uint32_t cursor_x;
    uint32_t cursor_y;
};

/* In a part of Panos's memory that it doesn't use. */
static volatile struct text_copy *copy(void)
{
    return (volatile struct text_copy *)(Machine_Base + 0x80000);
}

void hardware_set_cell(uint32_t x, uint32_t y, struct cell cell)
{
    const uint32_t colours =
        (uint32_t)pc_colours[cell.behind % 8] << 4 | pc_colours[cell.colour % 8];
    const uint8_t c = cell.c == BBC_POUND ? PC_POUND : cell.c;

    copy()->cells[(y * HARDWARE_COLUMNS) + x] = (uint16_t)(colours << 8 | c);
}

struct cell hardware_get_cell(uint32_t x, uint32_t y)
{
    const uint16_t bits = copy()->cells[(y * HARDWARE_COLUMNS) + x];
    const uint8_t c = (uint8_t)bits;
    const struct cell cell = {
        .c = c == PC_POUND ? BBC_POUND : c,
        .colour = pc_colours[bits >> 8 & 7],
        .behind = pc_colours[bits >> 12 & 7],
    };

    return cell;
}

void hardware_place_cursor(uint32_t x, uint32_t y)
{
    copy()->cursor_x = x;
    copy()->cursor_y = y;
}

/* These only matter where there is no picture. */

void hardware_set_rows(uint32_t rows)
{
    (void)rows;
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
