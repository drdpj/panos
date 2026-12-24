/* The colours of MODEs 0 to 6. A program draws in logical colours, and VDU 19 says what each looks
   like: one of 8 physical colours, or one of 8 that flash between one of those and its opposite. */
#include "io_picture.h"

enum {
    LOGICAL_COUNT = 16,
    FLASHING = 8, /* in a physical colour */
    OPPOSITE = 7, /* of a physical colour, with EOR */
    BRIGHT = 255,
    RED = 1,
    GREEN = 2,
    BLUE = 4,
};

static uint8_t physical_colours[LOGICAL_COUNT];
static bool is_second; /* the half of the time when flashing colours are the opposite */

/* Gives one of the machine's colours the look of one of the 8. */
static void show(uint32_t number, uint32_t colour)
{
    hardware_set_colour((uint8_t)number, (colour & RED) != 0 ? BRIGHT : 0,
                        (colour & GREEN) != 0 ? BRIGHT : 0, (colour & BLUE) != 0 ? BRIGHT : 0);
}

static void show_logical(uint32_t logical)
{
    const uint8_t physical = physical_colours[logical];
    uint32_t colour = physical & OPPOSITE;

    if ((physical & FLASHING) != 0 && is_second) {
        colour ^= OPPOSITE;
    }
    show(logical, colour);
    show(logical | COLOUR_INVERSE, colour ^ OPPOSITE);
}

void palette_set(uint32_t logical, uint32_t physical)
{
    const bool was_held = show_is_held;

    /* In a mode with fewer colours, the numbers go round again. */
    logical %= picture_mode->colours;
    show_is_held = true;
    physical_colours[logical] = (uint8_t)(physical % LOGICAL_COUNT);
    if (!picture_mode->is_teletext) {
        show_logical(logical);
    }
    show_is_held = was_held;
}

uint8_t palette_get(uint32_t logical)
{
    return physical_colours[logical % picture_mode->colours];
}

/* Sets the colours that each mode has at first. */
void palette_reset(void)
{
    static const uint8_t two[] = {0, 7};
    static const uint8_t four[] = {0, 1, 3, 7};

    for (uint32_t i = 0; i < picture_mode->colours; i++) {
        uint32_t physical = i;

        if (picture_mode->colours == 2) {
            physical = two[i];
        } else if (picture_mode->colours == 4) {
            physical = four[i];
        }
        palette_set(i, physical);
    }
    if (!picture_mode->is_teletext) {
        show(COLOUR_BLACK, 0);
        show(COLOUR_BLACK | COLOUR_INVERSE, OPPOSITE);
    }
}

void palette_flash(bool second)
{
    if (second == is_second) {
        return;
    }
    is_second = second;
    for (uint32_t i = 0; i < picture_mode->colours; i++) {
        if ((physical_colours[i] & FLASHING) != 0) {
            show_logical(i);
        }
    }
}
