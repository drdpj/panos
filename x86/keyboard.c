/* A PC keyboard with the UK layout. It gives the characters that a BBC Micro's would:
     - the pound sign is 96, so the ` key gives a pound sign too
     - Backspace and Delete give 127
     - F1 to F9 are the BBC Micro's f1 to f9, and F10 is f0. End is Copy. io/io_keys.c says what a
       program gets for these and the cursor keys

   Not here yet: the lights. */
#include "../io/io_keyboard.h"
#include "pc.h"

enum {
    KEYBOARD_DATA = 0x60,
    KEYBOARD_STATUS = 0x64,
    STATUS_HAS_DATA = 0x01,
};

/* The codes that the keyboard sends. The top bit is set when the key is let go. Some keys send
   EXTENDED first. */
enum {
    RELEASED = 0x80,
    EXTENDED = 0xE0,
    KEY_ESCAPE = 0x01,
    KEY_ENTER = 0x1C,
    KEY_CONTROL = 0x1D,
    KEY_LEFT_SHIFT = 0x2A,
    KEY_SLASH = 0x35,
    KEY_RIGHT_SHIFT = 0x36,
    KEY_CAPS_LOCK = 0x3A,
    KEY_F1 = 0x3B, /* and the next nine, up to F10 */
    KEY_F10 = 0x44,
    KEY_UP = 0x48,
    KEY_LEFT = 0x4B,
    KEY_RIGHT = 0x4D,
    KEY_END = 0x4F,
    KEY_DOWN = 0x50,
    KEY_DELETE = 0x53,
    KEY_BESIDE_LEFT_SHIFT = 0x56,
};

enum {
    DELETE = 127,
};

/* The character for each key, by its code. 0 means that the key has none. */
static const char plain[] = "\0\033"
                            "1234567890-=\177"
                            "\tqwertyuiop[]\r"
                            "\0asdfghjkl;'`"
                            "\0#zxcvbnm,./\0"
                            "*\0 ";
static const char shifted[] = "\0\033"
                              "!\"`$%^&*()_+\177"
                              "\tQWERTYUIOP{}\r"
                              "\0ASDFGHJKL:@\0"
                              "\0~ZXCVBNM<>?\0"
                              "*\0 ";

static bool shift_down;
static bool control_down;
static bool capitals;
static bool after_extended;

/* ---- Keys ---- */

static bool is_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/* The character for a key, with Shift, Caps Lock and Ctrl, or 0 if it has none. */
static char character_for(uint8_t key)
{
    char c = 0;

    if (key == KEY_BESIDE_LEFT_SHIFT) {
        c = shift_down ? '|' : '\\';
    } else if (key < sizeof plain - 1) {
        c = shift_down ? shifted[key] : plain[key];
    }
    if (capitals && is_letter(c)) {
        c ^= 'a' - 'A';
    }
    if (control_down && c >= '@' && c < DELETE) {
        c &= 31;
    }
    return c;
}

/* The cursor keys, and End for Copy. Returns 0 for any other. */
static uint8_t cursor_key_for(uint8_t key)
{
    switch (key) {
    case KEY_UP:
        return IO_KEY_UP;
    case KEY_DOWN:
        return IO_KEY_DOWN;
    case KEY_LEFT:
        return IO_KEY_LEFT;
    case KEY_RIGHT:
        return IO_KEY_RIGHT;
    case KEY_END:
        return IO_KEY_COPY;
    default:
        return 0;
    }
}

/* A key that sends EXTENDED first: the right-hand Ctrl, or one that isn't on the main part. */
static void extended_key(uint8_t key, bool pressed)
{
    if (key == KEY_CONTROL) {
        control_down = pressed;
    } else if (!pressed) {
        return;
    } else if (key == KEY_ENTER) {
        io_type('\r', true);
    } else if (key == KEY_SLASH) {
        io_type('/', true);
    } else if (key == KEY_DELETE) {
        io_type(DELETE, true);
    } else if (cursor_key_for(key) != 0) {
        io_type_function(cursor_key_for(key));
    }
}

/* A key that gives a character, or perhaps none. */
static void character_key(uint8_t key)
{
    const char c = character_for(key);

    if (c != 0) {
        io_type((uint8_t)c, key == KEY_ENTER);
    }
}

static void ordinary_key(uint8_t key, bool pressed)
{
    if (key == KEY_LEFT_SHIFT || key == KEY_RIGHT_SHIFT) {
        shift_down = pressed;
    } else if (key == KEY_CONTROL) {
        control_down = pressed;
    } else if (!pressed) {
        return;
    } else if (key == KEY_CAPS_LOCK) {
        capitals = !capitals;
    } else if (key == KEY_ESCAPE) {
        io_type_escape();
    } else if (key >= KEY_F1 && key <= KEY_F10) {
        io_type_function((uint8_t)(IO_KEY_FUNCTION + ((key - KEY_F1 + 1) % 10)));
    } else {
        character_key(key);
    }
}

/* Called when a key is pressed or let go. */
void keyboard_interrupt(void)
{
    uint8_t code = inb(KEYBOARD_DATA);

    if (code == EXTENDED) {
        after_extended = true;
        return;
    }

    uint8_t key = (uint8_t)(code & ~RELEASED);
    bool pressed = (code & RELEASED) == 0;
    if (after_extended) {
        after_extended = false;
        extended_key(key, pressed);
    } else {
        ordinary_key(key, pressed);
    }
    io_hold(shift_down, control_down, capitals);
}

/* Throws away what the keyboard sent before the start. */
void keyboard_start(void)
{
    while ((inb(KEYBOARD_STATUS) & STATUS_HAS_DATA) != 0) {
        inb(KEYBOARD_DATA);
    }
}
