/* The library of Pascal programs: writing to a text. The compiler gives a text of codes, which say
   what to do with the values that follow it. */
#include "pascal_library.h"
#include "real.h"

enum code {
    CODE_WIDTH_VALUE = 1, /* the width of the next item is a value */
    CODE_DECIMALS = 2,    /* and so is how many digits it has after the point */
    CODE_INTEGER = 4,
    CODE_CHARACTER = 5,
    CODE_BOOLEAN = 6,
    CODE_FIXED = 7,    /* a real number with a point */
    CODE_FLOATING = 8, /* and one with an exponent */
    CODE_TEXT = 9,
    CODE_NEW_LINE = 10,
    CODE_FILE = 11,
    CODE_WIDTH = 13,  /* the width is in the codes, */
    CODE_LENGTH = 15, /* and so is the length of a text */
};

enum {
    MOST_DECIMALS = 300,
};

struct writing {
    struct pascal_file *file;
    const uint32_t *values;
    uint32_t width;
    int32_t decimals;
    uint32_t length;
};

static uint32_t take(struct writing *writing)
{
    const uint32_t value = *writing->values;

    writing->values++;
    return value;
}

static void put_spaces(const struct writing *writing, uint32_t length)
{
    for (uint32_t i = length; i < writing->width; i++) {
        pascal_put_character(writing->file, ' ');
    }
}

static void put_text(const struct writing *writing, const char *text, uint32_t length)
{
    put_spaces(writing, length);
    for (uint32_t i = 0; i < length; i++) {
        pascal_put_character(writing->file, text[i]);
    }
}

/* A text that is too long for its width loses its end. A number doesn't. */
static void put_cut(const struct writing *writing, const char *text, uint32_t length)
{
    put_text(writing, text, length < writing->width ? length : writing->width);
}

static void put_integer(const struct writing *writing, int32_t number)
{
    char text[11];
    uint32_t at = sizeof text;
    uint32_t left = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;

    do {
        at--;
        text[at] = (char)('0' + (left % 10));
        left /= 10;
    } while (left != 0);
    if (number < 0) {
        at--;
        text[at] = '-';
    }
    put_text(writing, text + at, (uint32_t)sizeof text - at);
}

static void put_boolean(const struct writing *writing, uint32_t value)
{
    if (value != 0) {
        put_cut(writing, "True", 4);
    } else {
        put_cut(writing, "False", 5);
    }
}

/* ---- Real numbers ---- */

static uint64_t take_real(struct writing *writing)
{
    const uint64_t low = take(writing);

    return (uint64_t)take(writing) << 32 | low;
}

static void put_fixed(struct writing *writing)
{
    static char text[2 * REAL_MOST_DIGITS];
    const uint64_t bits = take_real(writing);

    put_text(writing, text, output_real(bits, 'f', writing->decimals, text));
}

static char digit_at(const struct real_digits *digits, uint32_t place)
{
    return place < digits->count ? digits->text[place] : '0';
}

/* " 1.2500e+001": a sign or a space, and as many digits as the width lets it have. */
static void put_floating(struct writing *writing)
{
    enum {
        OTHERS = 8, /* what isn't digits after the point */
    };

    static struct real_digits digits;
    const uint64_t bits = take_real(writing);
    uint32_t decimals = writing->width > OTHERS ? writing->width - OTHERS : 1;

    decimals = decimals < MOST_DECIMALS ? decimals : MOST_DECIMALS;
    real_to_digits(bits, (int32_t)decimals + 1, false, &digits);
    int32_t exponent = digits.count != 0 ? digits.point - 1 : 0;
    pascal_put_character(writing->file, bits >> 63 != 0 ? '-' : ' ');
    pascal_put_character(writing->file, digit_at(&digits, 0));
    pascal_put_character(writing->file, '.');
    for (uint32_t i = 1; i <= decimals; i++) {
        pascal_put_character(writing->file, digit_at(&digits, i));
    }
    pascal_put_character(writing->file, 'e');
    pascal_put_character(writing->file, exponent < 0 ? '-' : '+');
    exponent = exponent < 0 ? -exponent : exponent;
    pascal_put_character(writing->file, (char)('0' + (exponent / 100)));
    pascal_put_character(writing->file, (char)('0' + (exponent / 10 % 10)));
    pascal_put_character(writing->file, (char)('0' + (exponent % 10)));
}

/* ---- The codes ---- */

static uint32_t check_width(int32_t width)
{
    if (width <= 0) {
        pascal_fail("A field width must be greater than zero");
    }
    return (uint32_t)width;
}

/* Those that say how to write the next item. */
static bool prepare(struct writing *writing, uint8_t code, const uint8_t **next)
{
    switch (code) {
    case CODE_FILE:
        writing->file = pascal_find_file(take(writing));
        return true;
    case CODE_WIDTH_VALUE:
        writing->width = check_width((int32_t)take(writing));
        return true;
    case CODE_DECIMALS:
        writing->decimals = (int32_t)check_width((int32_t)take(writing));
        return true;
    case CODE_WIDTH:
        writing->width = **next;
        (*next)++;
        return true;
    case CODE_LENGTH:
        writing->length = **next;
        (*next)++;
        return true;
    default:
        return false;
    }
}

static void put_item(struct writing *writing, uint8_t code)
{
    char c;

    switch (code) {
    case CODE_INTEGER:
        put_integer(writing, (int32_t)take(writing));
        break;
    case CODE_CHARACTER:
        c = (char)take(writing);
        put_text(writing, &c, 1);
        break;
    case CODE_BOOLEAN:
        put_boolean(writing, take(writing));
        break;
    case CODE_FIXED:
        put_fixed(writing);
        break;
    case CODE_FLOATING:
        put_floating(writing);
        break;
    case CODE_TEXT:
        put_cut(writing, AT(take(writing)), writing->length);
        break;
    case CODE_NEW_LINE:
        pascal_put_character(writing->file, '\n');
        break;
    default:
        pascal_fail("Corrupt I/O program");
    }
}

/* The codes have their length before them. */
uint32_t pascal_write(const uint32_t *arguments)
{
    const uint8_t *next = AT(arguments[0]);
    const uint8_t *const end = next + 1 + *next;
    struct writing writing = {.values = arguments + 1};

    next++;
    real_round_halves_up(true);
    while (next < end) {
        const uint8_t code = *next;

        next++;
        if (!prepare(&writing, code, &next)) {
            put_item(&writing, code);
        }
    }
    real_round_halves_up(false);
    return 0;
}
