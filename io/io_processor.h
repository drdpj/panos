/* The I/O processor. Acorn's 32016 was a second processor, and the BBC Micro did everything outside
   its memory. Programs asked the BBC Micro's operating system, but some also reached into its
   memory, and even ran 6502 code there. This is as much of that side as Panos's programs need. It
   doesn't have a 6502. What the 6502 code of one program did is in io_edit.c. All of it is ours.

   Whatever has the keyboard and the screen calls these. */
#ifndef IO_PROCESSOR_H
#define IO_PROCESSOR_H

#include "../panos/panos.h"

/* ---- Memory (io_memory.c) ---- */

/* Sets the operating system's variables to what they are after a reset. */
void io_start(void);

/* An address in the I/O processor has 16_FFFF above it. These give 0, or do nothing, for any other,
   and io_find returns null if some of the bytes aren't there. */
uint8_t io_read(uint32_t address);
void io_write(uint32_t address, uint8_t value);
uint8_t *io_find(address_t address, uint32_t length);

/* The variables that OS_BYTE 166 to 255 read and change, by the number of the call. */
enum {
    IO_FIRST_VARIABLE = 166,
    IO_KEYBOARD_STATUS = 202, /* the bits below */
    IO_VDU_QUEUE = 218, /* how many bytes the last VDU code still needs, as a negative number */
    IO_TAB_KEY = 219,   /* the character that it gives */
    IO_KEYS_C0 = 221,   /* what characters from C0, D0, E0 and F0 up become */
    IO_KEYS_80 = 225,   /* the same from 80, 90, A0 and B0: the function keys */
    IO_ESCAPE_IS_CHARACTER = 229,
    IO_PRINTER = 245, /* its kind: 0 for none, 1 for the parallel port and 2 for the serial one */
    IO_NOT_PRINTED = 246,
    IO_CURSOR_KEYS = 237, /* 0 for editing on the screen, 1 for characters, 2 as function keys */
};

/* The bits of the keyboard's status. For the two locks, 0 means that it is on. */
enum {
    IO_SHIFT = 0x08,
    IO_CAPS_LOCK_OFF = 0x10,
    IO_SHIFT_LOCK_OFF = 0x20,
    IO_CONTROL = 0x40,
};

uint8_t io_variable(uint32_t number);
void io_set_variable(uint32_t number, uint8_t value);
/* What each of those calls does. *x and *y become the old value and that of the next variable. */
void io_change_variable(uint32_t number, uint32_t *x, uint32_t *y);

/* OS_BYTE 136: runs the code that the user vector points to. Returns an error if it isn't code that
   this knows. */
result_t io_run_code(void);

/* ---- Keys (io_keys.c) ---- */

/* The keys that aren't characters, as function keys. Add IO_KEY_SHIFTED and IO_KEY_CONTROLLED. */
enum {
    IO_KEY_FUNCTION = 0x80, /* and the number of the key, 0 to 9 */
    IO_KEY_COPY = 0x8B,
    IO_KEY_LEFT = 0x8C,
    IO_KEY_RIGHT = 0x8D,
    IO_KEY_DOWN = 0x8E,
    IO_KEY_UP = 0x8F,
    IO_KEY_SHIFTED = 0x10,
    IO_KEY_CONTROLLED = 0x20,
};

/* What a key becomes when it is read from the buffer, or -1 if it is then nothing. */
int32_t io_key_read(uint8_t key);
/* The code for the Tab key, with these bits of the status. */
uint8_t io_tab_key(uint32_t status);

/* ---- Edit (io_edit.c) ---- */

/* Is this the code that Edit has for the BBC Micro? */
bool io_edit_is_code(const uint8_t *code);
void io_edit_start(void);
bool io_edit_is_running(void);
/* OS_WORD 240, which its code answers. */
void io_edit_word(uint8_t *block);
/* Changes a key before it goes in the buffer. "own_key" is whether it was typed with the key that
   has its name: Return and not Ctrl-M, or Escape and not Ctrl-[. Returns -1 if it is the key for
   an emergency, which is an event instead. */
int32_t io_edit_key(uint8_t key, uint32_t status, bool own_key);
/* Writes a character. "write" is what would have written it. Its code shows the character after a
   VDU 127 in black on white. */
void io_edit_write(uint8_t c, void (*write)(uint8_t c));

#endif
