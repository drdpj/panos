/* The BBC Micro's keyboard. The machine calls these when keys are pressed, and OS_BYTE reads what
   was typed. (io_keyboard.c) */
#ifndef IO_KEYBOARD_H
#define IO_KEYBOARD_H

#include "io_processor.h"

/* ---- For the machine, in an interrupt or not ---- */

/* Says which of these are held down, and whether Caps Lock is on. */
void io_hold(bool shift, bool control, bool capitals);

/* A character was typed, with Shift, Ctrl and Caps Lock already in it. "own_key" is false if it was
   made with Ctrl and a letter, though it has a key of its own, such as Return. Tab is a character.
 */
void io_type(uint8_t c, bool own_key);
/* A function key or a cursor key: one of those in io_processor.h, without Shift or Ctrl. */
void io_type_function(uint8_t key);
void io_type_escape(void);

/* ---- For OS_BYTE ---- */

extern volatile bool io_escape_pressed;
/* Takes the next character, or returns -1 if there is none. */
int32_t io_take_key(void);
uint32_t io_count_keys(void);
void io_flush_keys(void);

/* ---- For whatever runs programs ---- */

/* These can be null. The first is told of an event, and returns whether anything wants it. The
   second is called while Panos waits for a key. */
extern bool (*io_event)(uint32_t event, uint32_t x, uint32_t y);
extern void (*io_waiting)(void);

#endif
