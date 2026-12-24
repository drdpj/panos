/* The shapes of characters in MODE 7, as the SAA5050 chip makes them, and how their dots fit the
   machine's picture. */
#include "io_picture.h"
#include "io_shapes.h"

enum {
    SHAPE_LINES = 10,
    SHAPE_WIDTH = 6,
};

/* One line of a block of graphics. A character has six blocks, two across and three down, and a bit
   for each. */
static uint32_t block_line(uint8_t c, uint32_t line, bool separated)
{
    static const uint8_t left_bits[] = {0x01, 0x04, 0x10};
    static const uint8_t right_bits[] = {0x02, 0x08, 0x40};
    const uint32_t part = (uint32_t)(line >= 3) + (line >= 7);
    uint32_t dots = 0;

    dots |= (c & left_bits[part]) != 0 ? 0x38u : 0;
    dots |= (c & right_bits[part]) != 0 ? 0x07u : 0;
    if (separated) {
        dots = line == 2 || line == 6 || line == 9 ? 0 : dots & 0x1Bu;
    }
    return dots;
}

bool teletext_is_block(uint8_t c, enum teletext_set set)
{
    return set != SET_TEXT && (c & 0x20) != 0;
}

/* One line of a character's shape, 6 dots across. */
static uint32_t shape_line(uint8_t c, enum teletext_set set, uint32_t line)
{
    if (teletext_is_block(c, set)) {
        return block_line(c, line, set == SET_SEPARATED);
    }
    return teletext_shapes[c - ' '][line];
}

/* Whether one dot of a shape is there. Dots are counted from the left, and those outside aren't. */
static bool has_dot(uint32_t shape, uint32_t column)
{
    return column < SHAPE_WIDTH && (shape >> (SHAPE_WIDTH - 1 - column) & 1) != 0;
}

/* Whether rounding fills a quarter of a dot that isn't there. It does if the dots on both sides of
   that quarter are there, the one beside it and the one above or below, but not the one between
   those two. So a diagonal line has no steps, but the inside of a square corner stays square. */
static bool is_rounded(uint32_t here, uint32_t next, uint32_t column, uint32_t side)
{
    return has_dot(here, side) && has_dot(next, column) && !has_dot(next, side);
}

/* One line of a character at twice the size of its shape, so that each dot has four quarters. The
   chip rounds letters, but not blocks. */
uint32_t teletext_line(uint8_t c, enum teletext_set set, uint32_t line)
{
    const uint32_t shape = line / 2;
    const uint32_t next_shape = line % 2 == 0 ? shape - 1 : shape + 1; /* above or below */
    const uint32_t here = shape_line(c, set, shape);
    const bool rounds = !teletext_is_block(c, set) && next_shape < SHAPE_LINES;
    const uint32_t next = rounds ? shape_line(c, set, next_shape) : 0;
    uint32_t dots = 0;

    for (uint32_t quarter = 0; quarter < 2 * SHAPE_WIDTH; quarter++) {
        const uint32_t column = quarter / 2;
        const uint32_t side = quarter % 2 == 0 ? column - 1 : column + 1; /* left or right */
        const bool is_set = has_dot(here, column) || is_rounded(here, next, column, side);

        dots = dots << 1 | (is_set ? 1 : 0);
    }
    return dots;
}

/* The machine's 256 colours are all the pairs of a colour and one behind it, with four steps from
   one to the other. That is how the 12 dots of a character become 16. */
void teletext_set_colours(void)
{
    /* How strong the colour is, for each step. If the one behind has a part of light and the colour
       doesn't, it is the other way round. */
    static const uint8_t strengths[] = {0, 153, 204, 255};

    for (uint32_t number = 0; number < 256; number++) {
        const uint32_t colour = number >> 5;
        const uint32_t behind = number >> 2 & 7;
        const uint32_t step = number & 3;
        uint8_t parts[3];

        for (uint32_t i = 0; i < 3; i++) {
            const bool on = (colour >> i & 1) != 0;

            if (on == ((behind >> i & 1) != 0)) {
                parts[i] = on ? 255 : 0;
            } else {
                parts[i] = strengths[on ? step : 3 - step];
            }
        }
        hardware_set_colour((uint8_t)number, parts[0], parts[1], parts[2]);
    }
}

/* Draws 6 dots as 8. So each of the 8 is three quarters of a dot wide. If those are all of one dot,
   it has that colour. If not, two are of one dot, and it is a mixture with more of that one. */
void teletext_draw_half(uint8_t *to, uint32_t dots, uint8_t pair)
{
    for (uint32_t i = 0; i < 8; i++) {
        const uint32_t start = 3 * i; /* in quarters */
        const uint32_t most = (start + 1) / 4;
        const uint32_t least = (start / 4) + ((start + 2) / 4) - most;

        to[i] = (uint8_t)(pair | (has_dot(dots, least) ? 1 : 0) | (has_dot(dots, most) ? 2 : 0));
    }
}
