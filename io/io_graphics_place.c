/* Places on the screen, in a program's units and in dots. */
#include "io_graphics.h"

enum {
    UNITS_ACROSS = 1280,
    UP_SHIFT = 2, /* a dot is always 4 units high */
};

struct point graphics_next;
struct point graphics_cursor;
struct point graphics_before;

/* These are in units. */
static struct point origin;
static struct point last; /* where the program went last, from the origin */

/* A dot is 2, 4 or 8 units wide. This is how far to shift for that. */
static uint32_t across_shift(void)
{
    uint32_t shift = 1;

    while (picture_mode->width << shift < UNITS_ACROSS) {
        shift++;
    }
    return shift;
}

static int16_t add(int16_t a, int16_t b)
{
    return (int16_t)(a + b);
}

static int16_t subtract(int16_t a, int16_t b)
{
    return (int16_t)(a - b);
}

void place_reset(void)
{
    static const struct point nowhere;

    origin = nowhere;
    last = nowhere;
    graphics_cursor = nowhere;
    graphics_before = nowhere;
}

struct point place_read(const uint8_t *given)
{
    const struct point point = {
        .x = (int16_t)(given[0] | given[1] << 8),
        .y = (int16_t)(given[2] | given[3] << 8),
    };

    return point;
}

struct point place_in_dots(struct point units)
{
    const struct point dots = {
        .x = (int16_t)(add(units.x, origin.x) >> across_shift()),
        .y = (int16_t)(add(units.y, origin.y) >> UP_SHIFT),
    };

    return dots;
}

struct point place_go(struct point units, bool relative)
{
    if (relative) {
        units.x = add(units.x, last.x);
        units.y = add(units.y, last.y);
    }
    last = units;
    return place_in_dots(units);
}

void place_from_cursor(void)
{
    last.x = subtract((int16_t)(graphics_cursor.x * (1 << across_shift())), origin.x);
    last.y = subtract((int16_t)(graphics_cursor.y * (1 << UP_SHIFT)), origin.y);
}

void place_set_origin(struct point new_origin)
{
    origin = new_origin;
    place_from_cursor();
}

static void write_point(uint8_t *block, struct point point)
{
    block[0] = (uint8_t)point.x;
    block[1] = (uint8_t)((uint16_t)point.x >> 8);
    block[2] = (uint8_t)point.y;
    block[3] = (uint8_t)((uint16_t)point.y >> 8);
}

void place_write_cursors(uint8_t *block)
{
    const struct point now = graphics_cursor;

    graphics_cursor = graphics_before;
    place_from_cursor();
    write_point(block, last);
    graphics_cursor = now;
    place_from_cursor();
    write_point(block + 4, last);
}

uint8_t place_variable(uint32_t number)
{
    enum {
        ORIGIN = 12,
        LAST = 16,
        BEFORE = 20,
        CURSOR = 36,
        POINT_SIZE = 4,
    };

    uint8_t bytes[POINT_SIZE];

    switch (number - (number % POINT_SIZE)) {
    case ORIGIN:
        write_point(bytes, origin);
        break;
    case LAST:
        write_point(bytes, last);
        break;
    case BEFORE:
        write_point(bytes, graphics_before);
        break;
    case CURSOR:
        write_point(bytes, graphics_cursor);
        break;
    default:
        return 0;
    }
    return bytes[number % POINT_SIZE];
}
