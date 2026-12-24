/* The hardware layer: all that the rest needs from a real machine. For another machine, write these
   procedures, and code that starts it. x86/ has them for a PC, pi/ for the Raspberry Pi, and
   tests/programs/run_tool.c for an ordinary program. Everything about the BBC Micro is above this,
   in io/. The names are ours.

   The machine calls some procedures too, when something happens. They are at the end. */
#ifndef HARDWARE_H
#define HARDWARE_H

#include "../disc/filing.h"
#include "../panos/programs.h"

/* ---- Memory ---- */

/* Panos and its programs have the 16 MB from Machine_Base, which is in panos/machine.h. Nothing
   else may be there, but the first 4 KB and the part from 64 KB to 1 MB aren't used. */

/* ---- The screen: a picture ---- */

/* This is what the BBC Micro shows, if the machine has a picture. io/io_picture.c draws it. */
enum {
    HARDWARE_PICTURE_WIDTH = 640,
    HARDWARE_PICTURE_HEIGHT = 512,
};

/* Returns where the picture is: a byte for each dot, in rows from the top left corner, with no gaps
   between them. The byte is the number of a colour. Returns null if there is no such picture. Then
   only the characters below can be seen. */
uint8_t *hardware_picture(void);
/* Says how a colour looks. Each part is from 0 to 255. */
void hardware_set_colour(uint8_t number, uint8_t red, uint8_t green, uint8_t blue);

/* ---- The screen: characters in rows of 80 ---- */

/* These are always told what text is on the screen, picture or not. Modes with fewer columns use
   those on the left. */

enum {
    HARDWARE_COLUMNS = 80,
    HARDWARE_USUAL_ROWS = 25,
    HARDWARE_MOST_ROWS = 32,
    HARDWARE_SHAPE_HEIGHT = 8,
};

/* A character has the BBC Micro's code, which is ASCII but that 96 is a pound sign. The colours are
   the BBC Micro's 8, from black to white. */
struct cell {
    uint8_t c;
    uint8_t colour;
    uint8_t behind;
};

void hardware_set_cell(uint32_t x, uint32_t y, struct cell cell);
struct cell hardware_get_cell(uint32_t x, uint32_t y);
/* 25 or 32. What was on the screen is lost. */
void hardware_set_rows(uint32_t rows);
void hardware_place_cursor(uint32_t x, uint32_t y);
void hardware_show_cursor(bool on);
/* Gives a character another shape: 8 rows of 8 dots. The highest bit is on the left. */
void hardware_define_character(uint8_t c, const uint8_t *shape);

/* A copy of every byte that is written to the screen, codes and all. It can go to a serial port. */
void hardware_log(uint8_t c);

/* ---- The printer and the serial port ---- */

/* If the machine has no such port, these do nothing, and nothing arrives. */
void hardware_print(uint8_t c);
void hardware_serial_start(uint32_t speed); /* in bits a second. At first it is 9,600 */
void hardware_serial_write(uint8_t c);
/* Takes a character that has arrived, or returns false if there is none. */
bool hardware_serial_read(uint8_t *c);

/* ---- Sound ---- */

/* Plays a note until the next call, at some cycles a second. 0 is silence. An interrupt calls this.
 */
void hardware_play(uint32_t frequency);

/* ---- Time ---- */

enum {
    HARDWARE_TICKS_IN_SECOND = 100,
};

uint32_t hardware_ticks(void); /* since the start */

struct date {
    uint32_t year; /* from 1900 */
    uint32_t month;
    uint32_t day;
    uint32_t hour;
    uint32_t minute;
    uint32_t second;
};

/* The date and time now. If the machine doesn't know, the date makes no sense. */
void hardware_read_date(struct date *date);

/* ---- Interrupts ---- */

/* Between these two, nothing that the machine calls can happen. */
void hardware_hold_interrupts(void);
void hardware_allow_interrupts(void);
/* Waits until something has happened. */
void hardware_wait(void);

/* ---- Discs ---- */

enum {
    HARDWARE_MOST_DISCS = 4,
};

/* Returns null if there is no such disc. */
struct block_device *hardware_find_disc(uint32_t number);

/* ---- Stopping ---- */

_Noreturn void hardware_stop(void);
/* Has the processor find something wrong, to try that out. */
void hardware_fail(void);
/* The tests have been run. If the machine can end and say so, it does. */
void hardware_end_tests(bool passed);
/* What Panos says that it is running on. */
extern const char hardware_name[];

/* Finds where a C procedure was called from: its address and the stack and frame pointers there.
   "frame" is the frame address of a procedure, and "count" is how many procedures there are from
   that one to the one that is wanted. Returns false if the machine can't tell. */
bool hardware_find_caller(struct environment *place, const void *frame, uint32_t count);

/* ---- What the machine calls ---- */

/* Starts everything, and doesn't return. "options" is a text that whoever started the machine can
   give: system/system.c says what. (system/system.c) */
_Noreturn void system_start(const char *options);

/* A hundredth of a second has gone. (system/program_events.c) */
void system_tick(void);

/* An interrupt has been dealt with, and the processor will go on at some address. Returns where it
   should go on instead, which is nearly always the same. (system/programs.c) */
uintptr_t system_after_interrupt(uintptr_t place);

/* The processor has found something wrong: one of the 32016's traps, by its number. If a command in
   the kernel was running, that is told, and may change where it goes on and its registers. Then the
   machine should go on from there. Returns false if none was running. (system/programs.c) */
bool system_exception(uint32_t trap, struct environment *place);

/* For keys there is io/io_keyboard.h. */

#endif
