/* The text on the screen. It has a window that text stays inside. io_vdu.c decides what to do with
   it. The machine is told what the text is, as well as the picture. */
#include "io_picture.h"
#include "io_screen.h"

enum {
    PHYSICAL_COUNT = 8,
    WHITE = 7,
};

static unsigned cursor_x; /* from the left of the screen, not of the window */
static unsigned cursor_y;
static uint8_t colour; /* logical colours */
static uint8_t behind;
static bool scrolls = true; /* when the cursor leaves the top or bottom of the window */

/* The text window. All four edges are inside it. */
static struct area window;
static bool has_window; /* VDU 28 has set it */

/* ---- Cells ---- */

static void set_cell(unsigned x, unsigned y, uint8_t c)
{
    const struct cell logical = {.c = c, .colour = colour, .behind = behind};
    const struct cell physical = {
        .c = c,
        .colour = palette_get(colour) % PHYSICAL_COUNT,
        .behind = palette_get(behind) % PHYSICAL_COUNT,
    };

    picture_put(x, y, logical);
    hardware_set_cell(x, y, physical);
}

static void clear_row(unsigned y)
{
    for (unsigned x = window.left; x <= window.right; x++) {
        set_cell(x, y, ' ');
    }
}

static void copy_row(unsigned from, unsigned to)
{
    for (unsigned x = window.left; x <= window.right; x++) {
        hardware_set_cell(x, to, hardware_get_cell(x, from));
    }
}

void screen_show_cursor(void)
{
    show_cursor_at(cursor_x, cursor_y);
}

/* ---- Moving the cursor ---- */

void screen_home(void)
{
    cursor_x = window.left;
    cursor_y = window.top;
}

bool screen_scrolls(void)
{
    return scrolls;
}

void screen_set_scrolling(bool on)
{
    scrolls = on;
}

/* Moves down a row. On the last row, scrolls the window instead, or goes to the first. */
void screen_down(void)
{
    if (cursor_y < window.bottom) {
        cursor_y++;
        return;
    }
    if (!scrolls) {
        cursor_y = window.top;
        return;
    }
    picture_scroll(&window, true);
    if (!has_window) {
        show_scrolled(true);
    }
    for (unsigned y = window.top; y < window.bottom; y++) {
        copy_row(y + 1, y);
    }
    clear_row(cursor_y); /* after VDU 5 the cursor can be below the window, and then so is this */
}

/* Moves up a row. On the first row, scrolls the window instead, or goes to the last.
   DIFFERENT: in MODEs 3, 6 and 7, once the screen has scrolled, a row can be partly at the end of
   the screen's memory and partly at its beginning. MOS 1.20 then loses the end of that row. */
void screen_up(void)
{
    if (cursor_y != window.top && cursor_y > 0) {
        cursor_y--;
        return;
    }
    if (!scrolls) {
        cursor_y = window.bottom;
        return;
    }
    picture_scroll(&window, false);
    if (!has_window) {
        show_scrolled(false);
    }
    for (unsigned y = window.bottom; y > window.top; y--) {
        copy_row(y - 1, y);
    }
    clear_row(window.top);
}

void screen_forward(void)
{
    if (cursor_x < window.right) {
        cursor_x++;
    } else {
        cursor_x = window.left;
        screen_down();
    }
}

void screen_back(void)
{
    if (cursor_x > window.left) {
        cursor_x--;
    } else {
        cursor_x = window.right;
        screen_up();
    }
}

/* Moves to a column and row of the window. If they are outside it, nothing happens. */
void screen_move_to(unsigned x, unsigned y)
{
    if (window.left + x <= window.right && window.top + y <= window.bottom) {
        cursor_x = window.left + x;
        cursor_y = window.top + y;
    }
}

/* Where the cursor is in the window. */
void screen_cursor(uint32_t *x, uint32_t *y)
{
    *x = cursor_x - window.left;
    *y = cursor_y - window.top;
}

/* Moves to the start of the row. */
void screen_return(void)
{
    cursor_x = window.left;
}

/* ---- The window and the colours ---- */

void screen_clear(void)
{
    if (!has_window) {
        show_from_start();
    }
    for (unsigned y = window.top; y <= window.bottom; y++) {
        clear_row(y);
    }
    screen_home();
}

void screen_default_window(void)
{
    has_window = false;
    window.left = 0;
    window.top = 0;
    window.right = picture_mode->columns - 1;
    window.bottom = picture_mode->rows - 1;
}

/* Sets the text window. If it isn't on the screen, returns false and changes nothing. The
   cursor stays where it is. */
bool screen_set_window(unsigned left, unsigned bottom, unsigned right, unsigned top)
{
    if (left > right || right >= picture_mode->columns || top > bottom ||
        bottom >= picture_mode->rows) {
        return false;
    }
    window.left = left;
    window.bottom = bottom;
    window.right = right;
    window.top = top;
    has_window = true;
    return true;
}

bool screen_cursor_is_outside(void)
{
    return cursor_x < window.left || cursor_x > window.right || cursor_y < window.top ||
           cursor_y > window.bottom;
}

/* The bytes that OS_BYTE 160 reads from where the BBC Micro keeps these. */
uint8_t screen_variable(uint32_t number)
{
    enum {
        WINDOW_LEFT = 8,
        WINDOW_BOTTOM = 9,
        WINDOW_RIGHT = 10,
        WINDOW_TOP = 11,
        CURSOR_X = 24,
        CURSOR_Y = 25,
    };

    switch (number) {
    case WINDOW_LEFT:
        return (uint8_t)window.left;
    case WINDOW_BOTTOM:
        return (uint8_t)window.bottom;
    case WINDOW_RIGHT:
        return (uint8_t)window.right;
    case WINDOW_TOP:
        return (uint8_t)window.top;
    case CURSOR_X:
        return (uint8_t)cursor_x;
    case CURSOR_Y:
        return (uint8_t)cursor_y;
    default:
        return 0;
    }
}

/* Sets the colour of the text or, for 128 and above, of what is behind it. In a mode with fewer
   colours, the numbers go round again. */
void screen_set_colour(uint8_t number)
{
    const uint8_t logical = (uint8_t)(number % picture_mode->colours);

    if (number >= 128) {
        behind = logical;
    } else {
        colour = logical;
    }
}

void screen_default_colours(void)
{
    colour = picture_mode->colours > WHITE ? WHITE : (uint8_t)(picture_mode->colours - 1);
    behind = 0;
}

/* ---- Characters ---- */

/* Writes a character at the cursor, and moves on. */
void screen_put(uint8_t c)
{
    set_cell(cursor_x, cursor_y, c);
    screen_forward();
}

/* The character at the cursor. */
uint8_t screen_character(void)
{
    return picture_character(cursor_x, cursor_y, behind);
}

/* Moves back, and clears the character there. */
void screen_delete(void)
{
    screen_back();
    set_cell(cursor_x, cursor_y, ' ');
}

/* For a new mode. The whole screen is clear already, but what the machine was told isn't. */
void screen_reset(void)
{
    scrolls = true;
    screen_default_colours();
    screen_default_window();
    screen_clear();
}
