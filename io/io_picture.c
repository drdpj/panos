/* The picture on the screen, as the BBC Micro has it in its memory. */
#include "io_picture.h"

enum {
    MODE_COUNT = 8,
};

static const struct mode modes[MODE_COUNT] = {
    {80, 32, 640, 2, 8, true, false},   {40, 32, 320, 4, 8, true, false},
    {20, 32, 160, 16, 8, true, false},  {80, 25, 640, 2, 10, false, false},
    {40, 32, 320, 2, 8, true, false},   {20, 32, 160, 4, 8, true, false},
    {40, 25, 320, 2, 10, false, false}, {40, 25, 320, 2, 10, false, true},
};

const struct mode *picture_mode = &modes[3];

static uint8_t dots[PICTURE_HEIGHT][PICTURE_WIDEST];

/* ---- Dots ---- */

uint8_t picture_dot(uint32_t x, uint32_t y)
{
    return dots[y][x];
}

void picture_set_dot(uint32_t x, uint32_t y, uint8_t colour)
{
    dots[y][x] = colour;
    show_changed(y);
}

/* ---- Characters ---- */

void picture_put(uint32_t column, uint32_t row, struct cell cell)
{
    const uint8_t *shape = shape_of(cell.c);
    const uint32_t top = row * picture_mode->row_height;
    const uint32_t left = column * CHARACTER_SIZE;

    if (picture_mode->is_teletext) {
        teletext_put(column, row, cell.c);
        return;
    }
    for (uint32_t line = 0; line < CHARACTER_SIZE; line++) {
        for (uint32_t i = 0; i < CHARACTER_SIZE; i++) {
            const bool on = (shape[line] >> (CHARACTER_SIZE - 1 - i) & 1) != 0;

            dots[top + line][left + i] = on ? cell.colour : cell.behind;
        }
        show_changed(top + line);
    }
}

static void copy_row(uint32_t from, uint32_t to, const struct area *area)
{
    const uint32_t height = picture_mode->row_height;

    if (picture_mode->is_teletext) {
        teletext_copy_row(from, to, area);
        return;
    }
    for (uint32_t line = 0; line < CHARACTER_SIZE; line++) {
        const uint8_t *source = dots[(from * height) + line];
        uint8_t *destination = dots[(to * height) + line];

        for (uint32_t x = area->left * CHARACTER_SIZE; x < (area->right + 1) * CHARACTER_SIZE;
             x++) {
            destination[x] = source[x];
        }
        show_changed((to * height) + line);
    }
}

void picture_scroll(const struct area *area, bool up)
{
    if (up) {
        for (uint32_t row = area->top; row < area->bottom; row++) {
            copy_row(row + 1, row, area);
        }
    } else {
        for (uint32_t row = area->bottom; row > area->top; row--) {
            copy_row(row - 1, row, area);
        }
    }
}

/* Is a character's shape the same as what is on the screen? */
static bool has_shape(uint8_t c, const uint8_t *seen)
{
    const uint8_t *shape = shape_of(c);

    for (uint32_t line = 0; line < CHARACTER_SIZE; line++) {
        if (shape[line] != seen[line]) {
            return false;
        }
    }
    return true;
}

/* The BBC Micro doesn't remember characters, only dots. So it looks for one with the right shape.
   Any dot that isn't in the colour behind the text is taken as part of the shape. */
uint8_t picture_character(uint32_t column, uint32_t row, uint8_t behind)
{
    enum {
        DELETE = 127, /* this has a shape, but isn't given */
    };

    uint8_t seen[CHARACTER_SIZE];

    if (picture_mode->is_teletext) {
        return teletext_get(column, row);
    }
    for (uint32_t line = 0; line < CHARACTER_SIZE; line++) {
        uint32_t bits = 0;

        for (uint32_t i = 0; i < CHARACTER_SIZE; i++) {
            const uint8_t dot =
                dots[(row * picture_mode->row_height) + line][(column * CHARACTER_SIZE) + i];
            bits = bits << 1 | (dot != behind ? 1 : 0);
        }
        seen[line] = (uint8_t)bits;
    }
    for (uint32_t c = ' '; c < 256; c++) {
        if (c != DELETE && has_shape((uint8_t)c, seen)) {
            return (uint8_t)c;
        }
    }
    return 0;
}

/* ---- Modes ---- */

/* The modes from 128 up are the same again, for a BBC Micro with more memory. */
void picture_set_mode(uint32_t number)
{
    show_is_held = true;
    picture_mode = &modes[number % MODE_COUNT];
    for (uint32_t y = 0; y < PICTURE_HEIGHT; y++) {
        for (uint32_t x = 0; x < PICTURE_WIDEST; x++) {
            dots[y][x] = 0;
        }
    }
    show_start();
    show_is_held = false;
}
