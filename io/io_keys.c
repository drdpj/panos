/* What keys become when a program reads them, as the BBC Micro's operating system does it. The keys
   from 80 up are the function keys, in groups of 16: alone, with Shift, with Ctrl, and with
   both. A variable for each group says what they are. */
#include "io_processor.h"

enum {
    FIRST_GROUP = 0x80,
    SECOND_HALF = 0xC0,
    GROUP_IGNORED = 0,
    GROUP_IS_STRINGS = 1, /* each gives a string that the user has set. There are none here */
    CURSOR_AS_CHARACTERS = 1,
    CURSOR_AS_FUNCTION_KEYS = 2,
    FIRST_CURSOR_CHARACTER = 0x87,
};

/* The cursor keys and Copy have their own variable, unless Shift or Ctrl is used too. */
static bool is_cursor_key(uint8_t key)
{
    return key >= IO_KEY_COPY && key <= IO_KEY_UP;
}

int32_t io_key_read(uint8_t key)
{
    if (key < FIRST_GROUP) {
        return key;
    }
    if (is_cursor_key(key) && io_variable(IO_CURSOR_KEYS) != CURSOR_AS_FUNCTION_KEYS) {
        return io_variable(IO_CURSOR_KEYS) == CURSOR_AS_CHARACTERS
                   ? key - IO_KEY_COPY + FIRST_CURSOR_CHARACTER
                   : -1;
    }
    const uint32_t group = (key - FIRST_GROUP) / 16u;
    const uint8_t base =
        key >= SECOND_HALF ? io_variable(IO_KEYS_C0 + group - 4) : io_variable(IO_KEYS_80 + group);

    if (base == GROUP_IGNORED || base == GROUP_IS_STRINGS) {
        return -1;
    }
    return (base + (key % 16)) & 0xFF;
}

/* If the user has made Tab a function key, Shift and Ctrl change it as they do the others. */
uint8_t io_tab_key(uint32_t status)
{
    uint8_t key = io_variable(IO_TAB_KEY);

    if (key >= FIRST_GROUP) {
        key ^= (status & IO_SHIFT) != 0 ? IO_KEY_SHIFTED : 0;
        key ^= (status & IO_CONTROL) != 0 ? IO_KEY_CONTROLLED : 0;
    }
    return key;
}
