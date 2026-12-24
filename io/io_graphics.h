/* The BBC Micro's graphics. The files with "graphics" and "plot" in their names share this.

   A program gives places in units, 1280 across and 1024 up, from the bottom left corner. Its places
   are measured from an origin that it can move. Inside, places are in dots, from the same corner,
   and may be off the screen. All of these are 16 bits on the BBC Micro, and go round there. */
#ifndef IO_GRAPHICS_H
#define IO_GRAPHICS_H

#include "io_picture.h"
#include "io_vdu.h"

struct point {
    int16_t x;
    int16_t y;
};

struct graphics_window {
    int16_t left;
    int16_t bottom;
    int16_t right;
    int16_t top;
};

/* What drawing does to a dot. The numbers are those of VDU 18. Others do nothing. */
enum action {
    ACTION_STORE,
    ACTION_OR,
    ACTION_AND,
    ACTION_EOR,
    ACTION_INVERT,
    ACTION_NOTHING,
};

struct pen {
    uint8_t action;
    uint8_t colour;
};

/* ---- io_graphics.c ---- */

extern struct graphics_window graphics_window;

struct pen graphics_foreground(void);
struct pen graphics_background(void);
void graphics_reset(void);                                /* for a new mode */
void graphics_default_colours(void);                      /* VDU 20 */
void graphics_default_windows(void);                      /* VDU 26 */
void graphics_set_colour(uint8_t action, uint8_t colour); /* VDU 18 */
void graphics_clear(void);                                /* VDU 16 */
/* VDU 24 and 29, with their parameters. */
void graphics_set_window(const uint8_t *given);
void graphics_set_origin(const uint8_t *given);

/* The byte that OS_BYTE 160 reads from where the BBC Micro keeps these. */
uint8_t graphics_variable(uint32_t number);

/* VDU 5: text at the graphics cursor. */
void graphics_put(uint8_t c);
/* Obeys a code that moves the cursor. Returns false for any other. */
bool graphics_move(uint8_t code);

/* ---- io_plot.c ---- */

/* VDU 25, with its parameters. */
void graphics_plot(const uint8_t *given);

/* ---- io_graphics_place.c ---- */

/* The last three places that a program has gone to, in dots: the next, the graphics cursor, and
   where that was before. */
extern struct point graphics_next;
extern struct point graphics_cursor;
extern struct point graphics_before;

void place_reset(void);
struct point place_read(const uint8_t *given); /* two 16-bit numbers */
/* Goes to a place in units, and returns it in dots. */
struct point place_go(struct point units, bool relative);
struct point place_in_dots(struct point units); /* without going there */
/* Works out the cursor's place in units from where it is in dots. */
void place_from_cursor(void);
void place_set_origin(struct point origin);
/* OS_WORD 13: the cursor before, and now, in units. */
void place_write_cursors(uint8_t *block);
uint8_t place_variable(uint32_t number);

/* ---- io_graphics_dot.c ---- */

/* On which sides of the window a place is. */
enum side {
    SIDE_LEFT = 1,
    SIDE_RIGHT = 2,
    SIDE_BELOW = 4,
    SIDE_ABOVE = 8,
};

uint32_t dot_sides(struct point point);
/* The colour of a dot. It must be in the window. */
uint8_t dot_read(struct point point);
/* These draw only what is in the window. */
void dot_draw(struct point point, struct pen pen);
void dot_draw_row(int16_t left, int16_t right, int16_t y, struct pen pen); /* both ends too */
/* OS_WORD 9: the colour of a place in units, or 255 if it isn't in the window. */
uint8_t graphics_read(const uint8_t *given);

/* ---- io_triangle.c ---- */

void triangle_draw(struct point a, struct point b, struct point c, struct pen pen);

#endif
