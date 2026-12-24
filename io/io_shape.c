/* The shapes of characters in MODEs 0 to 6. A program can change any of them. */
#include "io_picture.h"
#include "io_shapes.h"

enum {
    FIRST = 32,
    BUILT_IN = sizeof ordinary_shapes / sizeof *ordinary_shapes,
    FIRST_OTHER = 128, /* from here up, characters have no shape until a program gives them one */
    GROUP_SIZE = 32,
    GROUP_COUNT = 4, /* of those */
    SHAPE_COUNT = 256,
};

static uint8_t shapes[SHAPE_COUNT][CHARACTER_SIZE];
static bool is_changed[SHAPE_COUNT];
static uint32_t groups = 1; /* how many of the four have room of their own */

/* The BBC Micro has little room for shapes. So the 128 characters from 128 up use the same 32
   again and again, until a program asks for more room. */
static uint8_t with_own_shape(uint8_t c)
{
    if (c >= FIRST_OTHER && (c - (uint32_t)FIRST_OTHER) / GROUP_SIZE >= groups) {
        return (uint8_t)(FIRST_OTHER + (c % GROUP_SIZE));
    }
    return c;
}

/* A character that has no shape is empty. */
const uint8_t *shape_of(uint8_t c)
{
    const uint32_t number = c - (uint32_t)FIRST;
    const uint8_t own = with_own_shape(c);

    return is_changed[own] || number >= BUILT_IN ? shapes[own] : ordinary_shapes[number];
}

void shape_define(uint8_t c, const uint8_t *shape)
{
    const uint8_t own = with_own_shape(c);

    for (uint32_t i = 0; i < CHARACTER_SIZE; i++) {
        shapes[own][i] = shape[i];
    }
    is_changed[own] = true;
    hardware_define_character(c, shape);
}

/* OS_BYTE 20: gives more groups room of their own. The numbers above 3 are for the characters below
   128, which always have it here.
   DIFFERENT: the BBC Micro uses the room of 128 to 159 when one of those is changed, too. */
void shape_make_room(uint32_t more)
{
    groups = more < GROUP_COUNT ? more + 1 : GROUP_COUNT;
}
