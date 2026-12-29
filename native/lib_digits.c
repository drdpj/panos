/* The C library: the digits of real numbers. What these give is as in Acorn's library, but every
   digit is right here. */
#include "library.h"
#include "real.h"

enum {
    MOST_DIGITS = 80,  /* that a program can ask for */
    LOWEST_FIXED = -3, /* gcvt gives numbers from .0001 up without an exponent */
    MOST_ADDED_ZEROS = 4,
};

static uint64_t bits_of(const uint32_t *arguments)
{
    return (uint64_t)arguments[1] << 32 | arguments[0];
}

static bool is_negative(uint64_t bits)
{
    return bits >> 63 != 0;
}

static int32_t limit(uint32_t wanted)
{
    return wanted < MOST_DIGITS ? (int32_t)wanted : MOST_DIGITS;
}

/* A number that is just between two others becomes the one further from 0. */
static void get_digits(uint64_t bits, int32_t count, struct real_digits *digits)
{
    real_round_halves_up(true);
    real_to_digits(bits, count, false, digits);
    real_round_halves_up(false);
    if (digits->count == 0) {
        digits->point = 0;
    }
}

/* Puts digits, and then zeros, in a place that the next call uses again. */
static uint32_t give(const struct real_digits *digits, int32_t count, uint32_t point, uint32_t sign,
                     bool is_less)
{
    char *const text = library_data->digits;

    for (int32_t i = 0; i < count; i++) {
        text[i] = i < (int32_t)digits->count ? digits->text[i] : '0';
    }
    text[count] = 0;
    *(int32_t *)AT(point) = digits->point;
    *(int32_t *)AT(sign) = is_less;
    return ADDRESS_OF(text);
}

/* The number, how many digits, and places for where the point is and whether it is less than 0. */
uint32_t lib_ecvt(const uint32_t *arguments)
{
    const uint64_t bits = bits_of(arguments);
    const int32_t count = limit(arguments[2]);
    struct real_digits digits;

    get_digits(bits, count, &digits);
    return give(&digits, count, arguments[3], arguments[4], is_negative(bits));
}

/* The same, but so many digits after the point. If the number begins with zeros there, they aren't
   counted, as in Acorn's. */
uint32_t lib_fcvt(const uint32_t *arguments)
{
    const uint64_t bits = bits_of(arguments);
    int32_t count = limit(arguments[2]);
    struct real_digits digits;

    real_to_digits(bits, MOST_DIGITS, false, &digits);
    if (digits.count != 0 && digits.point > 0) {
        count = limit(arguments[2] + (uint32_t)digits.point);
    }
    get_digits(bits, count, &digits);
    return give(&digits, count, arguments[3], arguments[4], is_negative(bits));
}

/* ---- gcvt ---- */

static char *put_exponent(char *to, int32_t exponent)
{
    const uint32_t size = (uint32_t)(exponent < 0 ? -exponent : exponent);

    *to++ = 'e';
    *to++ = exponent < 0 ? '-' : '+';
    if (size >= 100) {
        *to++ = (char)('0' + (size / 100));
    }
    *to++ = (char)('0' + (size / 10 % 10));
    *to++ = (char)('0' + (size % 10));
    return to;
}

static char *put_digits(char *to, const struct real_digits *digits, int32_t from, int32_t end)
{
    for (int32_t i = from; i < end; i++) {
        *to++ = i >= 0 && i < (int32_t)digits->count ? digits->text[i] : '0';
    }
    return to;
}

/* The number, how many digits, and where to put the text, which is also the result. The text is as
   short as it can be: ".5", "100" and "1.e+10". */
uint32_t lib_gcvt(const uint32_t *arguments)
{
    const uint64_t bits = bits_of(arguments);
    char *to = library_text(arguments[3]);
    struct real_digits digits;

    get_digits(bits, limit(arguments[2]), &digits);
    int32_t count = (int32_t)digits.count;
    const int32_t point = digits.point;
    while (count > 1 && digits.text[count - 1] == '0') {
        count--;
    }
    if (is_negative(bits)) {
        *to++ = '-';
    }
    if (count == 0) {
        *to++ = '0';
    } else if (point - count > MOST_ADDED_ZEROS || point < LOWEST_FIXED) {
        *to++ = digits.text[0];
        *to++ = '.';
        to = put_digits(to, &digits, 1, count);
        to = put_exponent(to, point - 1);
    } else {
        to = put_digits(to, &digits, 0, point);
        if (count > point) {
            *to++ = '.';
            to = put_digits(to, &digits, point, count);
        }
    }
    *to = 0;
    return arguments[3];
}
