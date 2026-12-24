/* Drawing dots, and reading them. */
#include "io_graphics.h"

uint32_t dot_sides(struct point point)
{
    uint32_t sides = 0;

    if (point.x < graphics_window.left) {
        sides |= SIDE_LEFT;
    } else if (point.x > graphics_window.right) {
        sides |= SIDE_RIGHT;
    }
    if (point.y < graphics_window.bottom) {
        sides |= SIDE_BELOW;
    } else if (point.y > graphics_window.top) {
        sides |= SIDE_ABOVE;
    }
    return sides;
}

/* The picture's lines are counted from the top. */
static uint32_t line_of(int16_t y)
{
    return (uint32_t)(PICTURE_HEIGHT - 1 - y);
}

uint8_t dot_read(struct point point)
{
    return picture_dot((uint32_t)point.x, line_of(point.y));
}

/* What a dot becomes. */
static uint8_t result(uint8_t old, struct pen pen)
{
    switch (pen.action) {
    case ACTION_STORE:
        return pen.colour;
    case ACTION_OR:
        return old | pen.colour;
    case ACTION_AND:
        return old & pen.colour;
    case ACTION_EOR:
        return old ^ pen.colour;
    case ACTION_INVERT:
        return old ^ (uint8_t)(picture_mode->colours - 1);
    default:
        return old;
    }
}

void dot_draw(struct point point, struct pen pen)
{
    if (dot_sides(point) == 0) {
        picture_set_dot((uint32_t)point.x, line_of(point.y), result(dot_read(point), pen));
    }
}

void dot_draw_row(int16_t left, int16_t right, int16_t y, struct pen pen)
{
    struct point point = {.x = left, .y = y};

    if (left < graphics_window.left) {
        point.x = graphics_window.left;
    }
    if (right > graphics_window.right) {
        right = graphics_window.right;
    }
    for (; point.x <= right; point.x++) {
        dot_draw(point, pen);
    }
}

uint8_t graphics_read(const uint8_t *given)
{
    /* The BBC Micro forgets where the program went last, and so does this. */
    const struct point point = place_go(place_read(given), false);

    return picture_mode->has_graphics && dot_sides(point) == 0 ? dot_read(point) : 255;
}
