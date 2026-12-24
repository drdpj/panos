/* What the 6502 code of Panos's editor did in the BBC Micro. Edit loads it from "Edit6502-bbc", and
   needs it for its keys: Return, Escape, Delete, the space bar and some others are different keys
   with Shift and with Ctrl. It also shows control characters in black on white.

   The code intercepted the operating system's vectors. It had these jobs, by their addresses there:
     2A00  starting: sets how the function keys and some others work
     2A89  answers OS_WORD 240
     2B42  turns Shift Lock off, at each interrupt. This does it at each key
     2B69  changes a key before it goes in the buffer
     2C58  changes what is written to the screen */
#include "io_processor.h"

/* ---- Is it that code? ---- */

/* The length of the code itself, and a sum of it, so that none of it has to be here. */
enum {
    CODE_LENGTH = 0x2C1,
};

static const uint32_t code_sum = 0x87D2E5DFu;

bool io_edit_is_code(const uint8_t *code)
{
    uint32_t sum = 0x811C9DC5u;

    for (uint32_t i = 0; i < CODE_LENGTH; i++) {
        sum = (sum ^ code[i]) * 0x01000193u;
    }
    return sum == code_sum;
}

/* ---- Starting and stopping ---- */

enum {
    SETTING_COUNT = 11,
    CHARACTER_COUNT = 256,
    BELOW_CD = 0xCD, /* three characters from here become spaces */
    ABOVE_CF = 0xCF,
};

/* The variables that it changes, and what to. */
static const struct {
    uint8_t number;
    uint8_t value;
} settings[SETTING_COUNT] = {
    {IO_TAB_KEY, 0x8A},          {IO_KEYS_C0, 0xC0},     {IO_KEYS_C0 + 1, 0xD0},
    {IO_KEYS_C0 + 2, 0xE0},      {IO_KEYS_C0 + 3, 0xF0}, {IO_KEYS_80, 0x80},
    {IO_KEYS_80 + 1, 0x90},      {IO_KEYS_80 + 2, 0xA0}, {IO_KEYS_80 + 3, 0xB0},
    {IO_ESCAPE_IS_CHARACTER, 1}, {IO_CURSOR_KEYS, 2},
};

static bool running;
static uint8_t old_values[SETTING_COUNT];
static uint8_t translation[CHARACTER_COUNT]; /* what each key becomes at the end */
static bool next_is_reversed;

void io_edit_start(void)
{
    for (uint32_t i = 0; i < SETTING_COUNT; i++) {
        old_values[i] = io_variable(settings[i].number);
        io_set_variable(settings[i].number, settings[i].value);
    }
    for (uint32_t i = 0; i < CHARACTER_COUNT; i++) {
        translation[i] = i >= BELOW_CD && i <= ABOVE_CF ? ' ' : (uint8_t)i;
    }
    next_is_reversed = false;
    running = true;
}

static void stop(void)
{
    for (uint32_t i = 0; i < SETTING_COUNT; i++) {
        io_set_variable(settings[i].number, old_values[i]);
    }
    running = false;
}

bool io_edit_is_running(void)
{
    return running;
}

/* The program gives a number for what it wants in the third byte. The first two are the reply,
   which says that the code is there, and its version.

   DIFFERENT: to change what a key becomes, the original takes the key's number from its own page 0,
   where it can be anything, and not from the block. */
void io_edit_word(uint8_t *block)
{
    enum {
        STOP = 0,
        TRANSLATE = 3, /* the key in the next byte becomes the one after that */
        REPLY = 0x13,
        VERSION = 1,
    };

    block[0] = REPLY;
    block[1] = VERSION;
    if (block[2] == STOP) {
        stop();
    } else if (block[2] == TRANSLATE) {
        translation[block[3]] = block[4];
    }
}

/* ---- Keys ---- */

/* What is added to a key: alone, with Shift, with Ctrl, and with both. */
struct additions {
    uint8_t to_add[4];
};

static const struct additions for_return = {{0x00, 0xB4, 0xB5, 0xB6}};
static const struct additions for_escape = {{0xA9, 0xAA, 0xAB, 0xAC}};
static const struct additions for_delete = {{0x00, 0x4A, 0x4B, 0x4C}};
static const struct additions for_space = {{0x00, 0xAD, 0xAE, 0xAF}};
static const struct additions for_control = {{0x00, 0x00, 0x00, 0xE0}}; /* the others below it */
static const struct additions for_control_m = {{0x00, 0x00, 0xB3, 0xE0}};
static const struct additions for_zero = {{0x00, 0x00, 0x98, 0xA0}};
static const struct additions for_at = {{0x00, 0x8C, 0x00, 0x00}};
/* The digits and marks. The second is for the ones that are on a key with Shift. */
static const struct additions for_plain = {{0x00, 0x00, 0xA0, 0xB0}};
static const struct additions for_marks = {{0x00, 0x00, 0xB0, 0xA0}};

/* Finds what is added to a key, or null if that is nothing whatever is held down. */
static const struct additions *additions_for(uint8_t key, bool own_key)
{
    switch (key) {
    case '\r':
        return own_key ? &for_return : &for_control_m;
    case 27:
        return own_key ? &for_escape : &for_control;
    case 127:
        return &for_delete;
    case ' ':
        return &for_space;
    case '0':
        return &for_zero;
    case '@':
        return &for_at;
    default:
        break;
    }
    if (key < ' ') {
        return &for_control;
    }
    if (key < ',' || (key > '0' && key < '<')) {
        return &for_plain;
    }
    return key < '@' ? &for_marks : 0;
}

int32_t io_edit_key(uint8_t key, uint32_t status, bool own_key)
{
    const uint8_t emergency = 0xC7; /* Escape with Shift and Ctrl */
    const struct additions *additions = additions_for(key, own_key);

    if (additions) {
        const uint32_t held =
            ((status & IO_SHIFT) != 0 ? 1u : 0u) + ((status & IO_CONTROL) != 0 ? 2u : 0u);

        key = (uint8_t)(key + additions->to_add[held]);
    }
    return key == emergency ? -1 : translation[key];
}

/* ---- The screen ---- */

void io_edit_write(uint8_t c, void (*write)(uint8_t c))
{
    enum {
        COLOUR = 17,
        BLACK = 0,
        WHITE = 7,
        BEHIND = 128, /* added to a colour, for what is behind the text */
        DELETE = 127,
    };

    if (next_is_reversed) {
        const uint8_t codes[] = {
            COLOUR, BEHIND + WHITE, COLOUR, BLACK, c, COLOUR, BEHIND + BLACK, COLOUR, WHITE,
        };

        next_is_reversed = false;
        for (uint32_t i = 0; i < sizeof codes; i++) {
            write(codes[i]);
        }
    } else if (c == DELETE && io_variable(IO_VDU_QUEUE) == 0) {
        next_is_reversed = true;
    } else {
        write(c);
    }
}
