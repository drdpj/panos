/* MODE 7: teletext, as the SAA5050 chip draws it. A row is 40 characters. Those below 32 are codes
   that change how the rest of the row looks. A code takes up a place, which is a space, or the last
   block of graphics if the row has asked for that.

   The rules come from a study in Beebium, which compared it with pictures from a real BBC Micro.
   Some codes work at once, in their own place, and others only after it. */
#include "io_picture.h"

enum {
    COLUMNS = 40,
    ROWS = 25,
    LINES = 20,           /* of the machine's picture, for each row */
    CHARACTER_WIDTH = 16, /* the same */
    WHITE = 7,
};

/* The codes. Those from 1 to 7 are colours for text, and from 17 to 23 for graphics. */
enum {
    FLASH = 8,
    STEADY = 9,
    NORMAL_HEIGHT = 12,
    DOUBLE_HEIGHT = 13,
    CONCEAL = 24,
    CONTIGUOUS = 25,
    SEPARATED = 26,
    BLACK_BEHIND = 28,
    NEW_BEHIND = 29,
    HOLD = 30,
    RELEASE = 31,
    GRAPHICS_COLOURS = 16,
};

static uint8_t text[ROWS][COLUMNS];
static volatile bool is_changed[ROWS];
static bool has_flashing[ROWS];
/* Whether each row is the lower half of the one above it, which has characters of double height. */
static bool is_lower[ROWS + 1];

/* ---- A row ---- */

/* What the codes so far in a row have set. */
struct state {
    enum teletext_set set;
    bool separated;
    uint8_t colour;
    uint8_t behind;
    bool flashing;
    bool concealed;
    bool is_double;
    bool holding;
    uint8_t held; /* the last block of graphics, or a space */
    enum teletext_set held_set;
};

/* What is in one place of a row. */
struct place {
    uint8_t c;
    enum teletext_set set;
    uint8_t colour;
    uint8_t behind;
    bool flashing;
    bool concealed;
    bool is_double;
};

static void forget_held(struct state *state)
{
    state->held = ' ';
    state->held_set = SET_TEXT;
}

/* The codes that work in their own place. */
static void obey_at_once(struct state *state, uint8_t code)
{
    switch (code) {
    case STEADY:
        state->flashing = false;
        break;
    case NORMAL_HEIGHT:
    case DOUBLE_HEIGHT:
        if (state->is_double != (code == DOUBLE_HEIGHT)) {
            state->is_double = code == DOUBLE_HEIGHT;
            forget_held(state);
        }
        break;
    case CONCEAL:
        state->concealed = true;
        break;
    case CONTIGUOUS:
    case SEPARATED:
        state->separated = code == SEPARATED;
        if (state->set != SET_TEXT) {
            state->set = state->separated ? SET_SEPARATED : SET_GRAPHICS;
        }
        break;
    case BLACK_BEHIND:
        state->behind = 0;
        break;
    case NEW_BEHIND:
        state->behind = state->colour;
        break;
    case HOLD:
        state->holding = true;
        break;
    default:
        break;
    }
}

/* Those that work after it. */
static void obey_after(struct state *state, uint8_t code)
{
    if (code % GRAPHICS_COLOURS >= 1 && code % GRAPHICS_COLOURS <= WHITE) {
        state->colour = code % GRAPHICS_COLOURS;
        state->concealed = false;
        if (code < GRAPHICS_COLOURS) {
            state->set = SET_TEXT;
            forget_held(state);
        } else {
            state->set = state->separated ? SET_SEPARATED : SET_GRAPHICS;
        }
    } else if (code == FLASH) {
        state->flashing = true;
    } else if (code == RELEASE) {
        state->holding = false;
        forget_held(state);
    }
}

/* Works out what one place shows, and changes the state for the next. */
static struct place next_place(struct state *state, uint8_t c)
{
    struct place place;

    if (c < ' ') {
        obey_at_once(state, c);
        if (!state->holding) {
            forget_held(state);
        }
        place.c = state->held;
        place.set = state->held_set;
    } else {
        place.c = c;
        place.set = state->set;
        if (teletext_is_block(c, state->set) && !state->concealed) {
            state->held = c;
            state->held_set = state->set;
        }
    }
    place.colour = state->colour;
    place.behind = state->behind;
    place.flashing = state->flashing;
    place.concealed = state->concealed;
    place.is_double = state->is_double;
    if (c < ' ') {
        obey_after(state, c);
    }
    return place;
}

/* ---- Drawing ---- */

/* Which line of its shape a character has on a line of the row, or LINES if it isn't there. */
static uint32_t line_of(const struct place *place, uint32_t line, bool lower)
{
    if (place->is_double) {
        return (line / 2) + (lower ? LINES / 2 : 0);
    }
    return lower ? LINES : line;
}

static void draw_place(uint8_t *to, const struct place *place, bool lower)
{
    const uint8_t pair = (uint8_t)(place->colour << 5 | place->behind << 2);

    for (uint32_t line = 0; line < LINES; line++) {
        const uint32_t shape = line_of(place, line, lower);
        const uint32_t dots =
            place->concealed || shape == LINES ? 0 : teletext_line(place->c, place->set, shape);

        teletext_draw_half(to, dots >> 6, pair);
        teletext_draw_half(to + (CHARACTER_WIDTH / 2), dots & 0x3F, pair);
        to += HARDWARE_PICTURE_WIDTH;
    }
}

static void draw_row(uint8_t *picture, uint32_t row, bool flash_off)
{
    struct state state = {.colour = WHITE, .held = ' '};
    uint8_t *to = picture + (row * LINES * HARDWARE_PICTURE_WIDTH);
    bool any_double = false;

    has_flashing[row] = false;
    for (uint32_t column = 0; column < COLUMNS; column++) {
        struct place place = next_place(&state, text[row][column] & 0x7F);

        has_flashing[row] |= place.flashing;
        any_double |= place.is_double;
        place.concealed |= place.flashing && flash_off;
        draw_place(to + (column * CHARACTER_WIDTH), &place, is_lower[row]);
    }
    /* Whether the next row is a lower half depends on this one. */
    const bool next_is_lower = any_double && !is_lower[row];
    if (is_lower[row + 1] != next_is_lower) {
        is_lower[row + 1] = next_is_lower;
        if (row + 1 < ROWS) {
            is_changed[row + 1] = true;
        }
    }
}

void teletext_draw(uint8_t *picture, bool flash_off)
{
    static bool flash_was_off;
    const bool flashes = flash_off != flash_was_off;

    flash_was_off = flash_off;
    for (uint32_t row = 0; row < ROWS; row++) {
        if (is_changed[row] || (flashes && has_flashing[row])) {
            is_changed[row] = false;
            draw_row(picture, row, flash_off);
        }
    }
}

/* ---- Changing ---- */

void teletext_start(void)
{
    teletext_set_colours();
    for (uint32_t row = 0; row < ROWS; row++) {
        is_changed[row] = true;
        is_lower[row] = false;
        for (uint32_t column = 0; column < COLUMNS; column++) {
            text[row][column] = ' ';
        }
    }
}

static void put(uint32_t column, uint32_t row, uint8_t c)
{
    text[row][column] = c;
    __atomic_signal_fence(__ATOMIC_SEQ_CST);
    is_changed[row] = true;
}

/* The chip has three marks in other places than ASCII, so the operating system changes these. Those
   from 128 up are the same again, unchanged. That is also how a program writes the codes. */
enum {
    MOVED_COUNT = 3,
};

static const uint8_t in_ascii[MOVED_COUNT] = {'#', '_', '`'};
static const uint8_t in_chip[MOVED_COUNT] = {'_', '`', '#'};

static uint8_t translate(uint8_t c, const uint8_t *from, const uint8_t *to)
{
    for (uint32_t i = 0; i < MOVED_COUNT; i++) {
        if (c == from[i]) {
            return to[i];
        }
    }
    return c;
}

void teletext_put(uint32_t column, uint32_t row, uint8_t c)
{
    put(column, row, translate(c, in_ascii, in_chip));
}

uint8_t teletext_get(uint32_t column, uint32_t row)
{
    return translate(text[row][column], in_chip, in_ascii);
}

void teletext_copy_row(uint32_t from, uint32_t to, const struct area *area)
{
    for (uint32_t column = area->left; column <= area->right; column++) {
        put(column, to, text[from][column]);
    }
}
