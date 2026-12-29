/* What io_vdu.c can do with the screen. Columns and rows are counted from the top left corner, from
   0. When the cursor leaves the text window it comes back on the other side, a row further on. */
#ifndef IO_SCREEN_H
#define IO_SCREEN_H

#include "../hardware/hardware.h"

void screen_reset(void);
void screen_show_cursor(void); /* moves the flashing cursor to where the next character will go */

/* Characters. */
void screen_put(uint8_t c);
void screen_delete(void);
void screen_clear(void);

/* Moving the cursor. */
void screen_home(void);
void screen_return(void);
void screen_down(void);
void screen_up(void);
void screen_forward(void);
void screen_back(void);
void screen_move_to(unsigned x, unsigned y);

void screen_cursor(uint32_t *x, uint32_t *y);
uint8_t screen_character(void); /* the one at the cursor */

/* Whether the window scrolls when the cursor leaves it. */
bool screen_scrolls(void);
void screen_set_scrolling(bool on);

/* The text window and the colours. */
void screen_default_window(void);
bool screen_set_window(unsigned left, unsigned bottom, unsigned right, unsigned top);
bool screen_cursor_is_outside(void); /* of the window */
void screen_default_colours(void);
void screen_set_colour(uint8_t number);

/* Bytes that OS_BYTE 160 reads. */
uint8_t screen_variable(uint32_t number);

/* ---- io_vdu.c ---- */

void io_vdu_start(void);
bool io_vdu_write(uint8_t c); /* returns whether it is for the printer too, after VDU 2 */
uint8_t io_vdu_mode(void);
uint8_t io_vdu_status(void);
void io_vdu_set_status(uint8_t value);
uint8_t io_vdu_queue(void); /* how many bytes the last code still needs, as a negative number */
uint8_t io_vdu_variable(uint32_t number); /* for OS_BYTE 160 */

/* ---- io_show.c ---- */

/* Shows what has changed since the last time. */
void io_vdu_refresh(void);
/* The machine had no picture when the mode began, and has one now. */
void io_vdu_add_picture(void);
/* Shows no cursor, whatever programs say, for a machine that shows several of these pictures. */
void io_vdu_hide_cursor(bool is_hidden);
/* Waits for the next frame, unless the machine has no picture. */
void io_vdu_wait(void);

#endif
