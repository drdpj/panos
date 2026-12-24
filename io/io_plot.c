/* VDU 25, which draws points, lines, triangles and rows. It draws the same dots as MOS 1.20. */
#include "io_graphics.h"

/* The first plot codes of each kind. There are 8 of each, for how to move and what to draw with. */
enum {
    PLOT_POINT = 64,
    PLOT_FILL_ROW = 72,
    PLOT_TRIANGLE = 80,
    PLOT_BLANK_ROW = 88,
    PLOT_END = 96,
    KIND_SIZE = 8,
    /* In a code: */
    PEN = 3,
    ABSOLUTE = 4,
    LINE_TWICE_AT_END = 8, /* the last point is drawn twice, so if it inverts it isn't changed */
    LINE_DOTTED = 16,
    LINE_END = 32,
};

/* ---- Lines ---- */

/* A line, as the BBC Micro draws it: it goes along the longer way, called "main" here, from the
   lower end, and now and then takes a step on the other. */
struct line {
    struct point point;
    bool main_is_x;
    int16_t other_step;
    uint16_t main;
    uint16_t other;
    uint16_t error;
};

/* Is the line longer up than across? This compares 16-bit numbers as the BBC Micro does. */
static bool is_steep(int16_t across, int16_t up)
{
    const uint32_t x = (uint16_t)across;
    const uint32_t y = (uint16_t)up;
    const bool carry = (across < 0) == (up < 0) ? y >= x : x + y > UINT16_MAX;

    return carry != (up < 0);
}

static uint16_t size(int16_t number)
{
    return (uint16_t)(number < 0 ? -number : number);
}

static void step(struct line *line)
{
    const uint16_t old = line->error;

    line->error = (uint16_t)(old - line->other);
    if (old < line->other) {
        line->error = (uint16_t)(line->error + line->main);
        if (line->main_is_x) {
            line->point.y = (int16_t)(line->point.y + line->other_step);
        } else {
            line->point.x = (int16_t)(line->point.x + line->other_step);
        }
    }
    if (line->main_is_x) {
        line->point.x++;
    } else {
        line->point.y++;
    }
}

static void draw_line(struct point from, struct point to, bool dotted, struct pen pen)
{
    const int16_t across = (int16_t)(from.x - to.x);
    const int16_t up = (int16_t)(from.y - to.y);
    const bool steep = is_steep(across, up);
    const uint16_t main = size(steep ? up : across);
    struct line line = {
        .point = (steep ? up : across) < 0 ? from : to,
        .main_is_x = !steep,
        .other_step = (across < 0) != (up < 0) ? -1 : 1,
        .main = main,
        .other = size(steep ? across : up),
        .error = main / 2,
    };

    if ((dot_sides(from) & dot_sides(to)) != 0) {
        return; /* all of it is outside */
    }
    for (uint32_t i = 0; i <= main; i++) {
        if (!dotted || i % 2 == 0) {
            dot_draw(line.point, pen);
        }
        step(&line);
    }
}

/* ---- Rows ---- */

static bool is_background(struct point point)
{
    return dot_read(point) == graphics_background().colour;
}

/* There is no row to draw. The cursor before this one is then a dot too high, which does no good,
   but the BBC Micro does it. It changes only the low byte, so from 255 it goes to 0. */
static void fail_at_cursor(void)
{
    const uint32_t y = (uint16_t)graphics_cursor.y;

    graphics_cursor.y = (int16_t)((y & 0xFF00) | ((y + 1) & 0xFF));
}

/* Goes from the next place to the left while there is only background there, and then to the right,
   and draws that row. The cursors become the two ends. */
static void fill_row(struct pen pen)
{
    struct point left = graphics_next;
    struct point right = graphics_next;

    graphics_cursor = graphics_next;
    if (dot_sides(left) != 0 || !is_background(left)) {
        fail_at_cursor();
        return;
    }
    while (left.x > graphics_window.left) {
        left.x--;
        if (!is_background(left)) {
            left.x++;
            break;
        }
    }
    while (right.x < graphics_window.right) {
        right.x++;
        if (!is_background(right)) {
            right.x--;
            break;
        }
    }
    dot_draw_row(left.x, right.x, left.y, pen);
    graphics_cursor = left;
    graphics_next = right;
}

/* Goes to the right until there is background, and draws that row. */
static void blank_row(struct pen pen)
{
    struct point end = graphics_next;

    graphics_cursor = graphics_next;
    if (dot_sides(end) != 0) {
        fail_at_cursor();
        return;
    }
    while (end.x <= graphics_window.right && !is_background(end)) {
        end.x++;
    }
    end.x--;
    dot_draw_row(graphics_next.x, end.x, end.y, pen);
    graphics_next = end;
}

/* ---- The codes ---- */

/* The cursor goes to the next place, and where it was is remembered. */
static void move_cursor(void)
{
    graphics_before = graphics_cursor;
    graphics_cursor = graphics_next;
}

static struct pen pen_for(uint8_t code)
{
    static const struct pen nothing = {.action = ACTION_NOTHING};
    static const struct pen inverse = {.action = ACTION_INVERT};

    switch (code & PEN) {
    case 0:
        return nothing;
    case 1:
        return graphics_foreground();
    case 2:
        return inverse;
    default:
        return graphics_background();
    }
}

static void plot_line(uint8_t code, struct pen pen)
{
    if ((code & LINE_TWICE_AT_END) != 0) {
        dot_draw(graphics_next, pen);
    }
    draw_line(graphics_cursor, graphics_next, (code & LINE_DOTTED) != 0, pen);
}

/* Draws a row, and has the cursor's place in units follow it. */
static void plot_row(uint8_t code, struct pen pen)
{
    if (code < PLOT_TRIANGLE) {
        fill_row(pen);
    } else {
        blank_row(pen);
    }
    move_cursor();
    place_from_cursor();
}

void graphics_plot(const uint8_t *given)
{
    const uint8_t code = given[0];
    const struct pen pen = pen_for(code);

    graphics_next = place_go(place_read(given + 1), (code & ABSOLUTE) == 0);
    if (code == ABSOLUTE) {
        move_cursor();
    } else if (code < LINE_END) {
        plot_line(code, pen);
        move_cursor();
    } else if (code < PLOT_POINT || code >= PLOT_END) {
        /* These need another ROM. Some have moved the cursor before the BBC Micro finds that. */
        if (code >= PLOT_END && code < 128) {
            graphics_cursor = graphics_next;
        }
    } else if (code < PLOT_FILL_ROW) {
        dot_draw(graphics_next, pen);
        move_cursor();
    } else if (code >= PLOT_TRIANGLE && code < PLOT_BLANK_ROW) {
        triangle_draw(graphics_next, graphics_before, graphics_cursor, pen);
        move_cursor();
    } else {
        plot_row(code, pen);
    }
}
