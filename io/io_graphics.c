/* The graphics window and colours, and text at the graphics cursor. */
#include "io_graphics.h"

struct graphics_window graphics_window;

static struct pen foreground;
static struct pen background;

struct pen graphics_foreground(void)
{
    return foreground;
}

struct pen graphics_background(void)
{
    return background;
}

/* ---- Colours ---- */

void graphics_default_colours(void)
{
    enum {
        WHITE = 7,
    };

    const uint32_t last = picture_mode->colours - 1;

    foreground.action = ACTION_STORE;
    foreground.colour = (uint8_t)(last > WHITE ? WHITE : last);
    background.action = ACTION_STORE;
    background.colour = 0;
}

/* From 128 up, the colour is for the background. */
void graphics_set_colour(uint8_t action, uint8_t colour)
{
    struct pen *pen = colour >= 128 ? &background : &foreground;

    pen->action = action;
    pen->colour = (uint8_t)(colour % picture_mode->colours);
}

/* ---- The window ---- */

static void set_whole_window(void)
{
    graphics_window.left = 0;
    graphics_window.bottom = 0;
    graphics_window.right = (int16_t)(picture_mode->width - 1);
    graphics_window.top = PICTURE_HEIGHT - 1;
}

void graphics_default_windows(void)
{
    place_reset();
    set_whole_window();
}

/* If the window isn't on the screen, or has no size, nothing happens. */
void graphics_set_window(const uint8_t *given)
{
    const struct point low = place_read(given);
    const struct point high = place_read(given + 4);

    if ((int16_t)(high.x - low.x) < 0 || (int16_t)(high.y - low.y) < 0) {
        return;
    }
    const struct point corner = place_in_dots(low);
    const struct point other = place_in_dots(high);
    if (corner.x >= 0 && corner.y >= 0 && other.x >= 0 && other.x < (int32_t)picture_mode->width &&
        other.y >= 0 && other.y < PICTURE_HEIGHT) {
        graphics_window.left = corner.x;
        graphics_window.bottom = corner.y;
        graphics_window.right = other.x;
        graphics_window.top = other.y;
    }
}

void graphics_set_origin(const uint8_t *given)
{
    place_set_origin(place_read(given));
}

void graphics_reset(void)
{
    graphics_default_colours();
    graphics_default_windows();
}

void graphics_clear(void)
{
    if (!picture_mode->has_graphics) {
        return;
    }
    for (int16_t y = graphics_window.bottom; y <= graphics_window.top; y++) {
        dot_draw_row(graphics_window.left, graphics_window.right, y, background);
    }
}

uint8_t graphics_variable(uint32_t number)
{
    const int16_t window[] = {
        graphics_window.left,
        graphics_window.bottom,
        graphics_window.right,
        graphics_window.top,
    };

    if (number / 2 < sizeof window / sizeof *window) {
        return (uint8_t)((uint16_t)window[number / 2] >> (number % 2 * 8));
    }
    return place_variable(number);
}

/* ---- Text at the graphics cursor ---- */

/* Moves along or up, unless that leaves the window. Returns false if it does. The cursor is the top
   left corner of a character. A cursor that was outside already may go anywhere. */
static bool move(int16_t across, int16_t up)
{
    const bool was_outside = dot_sides(graphics_cursor) != 0;

    graphics_cursor.x = (int16_t)(graphics_cursor.x + across);
    graphics_cursor.y = (int16_t)(graphics_cursor.y + up);
    return was_outside || dot_sides(graphics_cursor) == 0;
}

static void go_down(void)
{
    if (!move(0, -CHARACTER_SIZE)) {
        graphics_cursor.y = graphics_window.top;
    }
}

static void go_up(void)
{
    if (!move(0, CHARACTER_SIZE)) {
        graphics_cursor.y = (int16_t)(graphics_window.bottom + CHARACTER_SIZE - 1);
    }
}

static void go_forward(void)
{
    if (!move(CHARACTER_SIZE, 0)) {
        graphics_cursor.x = graphics_window.left;
        go_down();
    }
}

static void go_back(void)
{
    if (!move(-CHARACTER_SIZE, 0)) {
        graphics_cursor.x = (int16_t)(graphics_window.right - (CHARACTER_SIZE - 1));
        go_up();
    }
}

static void draw_character(uint8_t c, struct pen pen)
{
    const uint8_t *shape = shape_of(c);

    for (int32_t line = 0; line < CHARACTER_SIZE; line++) {
        for (int32_t i = 0; i < CHARACTER_SIZE; i++) {
            const struct point point = {
                .x = (int16_t)(graphics_cursor.x + i),
                .y = (int16_t)(graphics_cursor.y - line),
            };

            if ((shape[line] >> (CHARACTER_SIZE - 1 - i) & 1) != 0) {
                dot_draw(point, pen);
            }
        }
    }
}

void graphics_put(uint8_t c)
{
    draw_character(c, foreground);
    go_forward();
    place_from_cursor();
}

/* Moves back, and fills the character there with the background. */
static void delete(void)
{
    const struct pen pen = {.action = ACTION_STORE, .colour = background.colour};

    go_back();
    draw_character(127, pen);
}

bool graphics_move(uint8_t code)
{
    switch (code) {
    case VDU_BACK:
        go_back();
        break;
    case VDU_FORWARD:
        go_forward();
        break;
    case VDU_DOWN:
        go_down();
        break;
    case VDU_UP:
        go_up();
        break;
    case VDU_CLEAR:
        graphics_clear();
        graphics_cursor.x = graphics_window.left;
        graphics_cursor.y = graphics_window.top;
        break;
    case VDU_RETURN:
        graphics_cursor.x = graphics_window.left;
        break;
    case VDU_HOME:
        graphics_cursor.x = graphics_window.left;
        graphics_cursor.y = graphics_window.top;
        break;
    case VDU_TAB:
        return true; /* this does nothing */
    case VDU_DELETE:
        delete();
        break;
    default:
        return false;
    }
    place_from_cursor();
    return true;
}
