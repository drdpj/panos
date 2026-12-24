/* The picture on the screen, dot by dot, for the files that draw in it. io_screen.h is for the
   rest.

   Each mode has its own size of dot. The picture is kept in those dots, each with the number of its
   logical colour. What the machine shows is always 640 by 512, so a dot becomes a block there. Only
   the clock's interrupt changes what the machine shows, 50 times in a second. */
#ifndef IO_PICTURE_H
#define IO_PICTURE_H

#include "../hardware/hardware.h"

struct mode {
    uint32_t columns; /* of characters */
    uint32_t rows;
    uint32_t width;      /* in dots. The height is 256 */
    uint32_t colours;    /* 2, 4 or 16 */
    uint32_t row_height; /* in dots. If it is more than 8, the rest are gaps, and always black */
    bool has_graphics;
    bool is_teletext;
};

enum {
    PICTURE_HEIGHT = 256,
    PICTURE_WIDEST = 640,
    CHARACTER_SIZE = 8,
};

/* A rectangle of characters. All four edges are inside it, and rows are counted from the top. */
struct area {
    uint32_t left;
    uint32_t bottom;
    uint32_t right;
    uint32_t top;
};

/* ---- io_picture.c ---- */

extern const struct mode *picture_mode; /* the current one */

void picture_set_mode(uint32_t number);
/* Dots are counted from the top left corner. */
uint8_t picture_dot(uint32_t x, uint32_t y);
void picture_set_dot(uint32_t x, uint32_t y, uint8_t colour);
/* Draws a character at a column and row. */
void picture_put(uint32_t column, uint32_t row, struct cell cell);
/* Moves the rows of an area up by one, or down. The row that is uncovered stays as it was. */
void picture_scroll(const struct area *area, bool up);
/* Which character is at a column and row, as OS_BYTE 135 tells it: 0 if it is none. */
uint8_t picture_character(uint32_t column, uint32_t row, uint8_t behind);

/* ---- io_show.c: what the machine shows ---- */

/* While this is true, the interrupt leaves the machine's picture alone. */
extern volatile bool show_is_held;

void show_start(void);         /* the mode has changed */
void show_changed(uint32_t y); /* a line of dots has changed */
/* These follow where MOS has the start of the screen in its memory. */
void show_from_start(void);  /* it is at the beginning */
void show_scrolled(bool up); /* it has moved by a row */
/* VDU 23 has changed one of the two registers that say where the video chip starts. */
void show_set_start(bool low_register, uint8_t value);
void show_cursor_at(uint32_t column, uint32_t row);
void show_cursor(bool on);

/* ---- io_shape.c: the shapes of characters ---- */

/* 8 bytes from the top, with the highest bit on the left. */
const uint8_t *shape_of(uint8_t c);
void shape_define(uint8_t c, const uint8_t *shape);
void shape_make_room(uint32_t more); /* OS_BYTE 20 */

/* ---- io_palette.c ---- */

/* The machine's colours have these numbers in MODEs 0 to 6: a logical colour, or the same with
   INVERSE for the cursor on it. */
enum {
    COLOUR_BLACK = 16, /* always */
    COLOUR_INVERSE = 32,
};

void palette_reset(void);
void palette_set(uint32_t logical, uint32_t physical);
uint8_t palette_get(uint32_t logical);
void palette_flash(bool second);

/* ---- io_teletext.c ---- */

void teletext_start(void);
void teletext_put(uint32_t column, uint32_t row, uint8_t c);
uint8_t teletext_get(uint32_t column, uint32_t row);
void teletext_copy_row(uint32_t from, uint32_t to, const struct area *area);
/* Draws the rows that have changed. "flash_off" is whether flashing text is hidden now. */
void teletext_draw(uint8_t *picture, bool flash_off);

/* ---- io_teletext_shape.c ---- */

/* How a character is drawn. */
enum teletext_set {
    SET_TEXT,
    SET_GRAPHICS,  /* six blocks */
    SET_SEPARATED, /* the same, with gaps around each block */
};

bool teletext_is_block(uint8_t c, enum teletext_set set);
/* One of the 20 lines of a character, 12 dots across. The highest bit is on the left. */
uint32_t teletext_line(uint8_t c, enum teletext_set set, uint32_t line);
void teletext_set_colours(void);
/* Draws 6 dots as 8 of the machine's. "pair" is the first of the machine's colours for the two
   that these have. */
void teletext_draw_half(uint8_t *to, uint32_t dots, uint8_t pair);

#endif
