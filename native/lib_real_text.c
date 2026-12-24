/* The C library: real numbers as text, in the three ways that printf has. */
#include "library.h"
#include "real.h"

enum {
    USUAL_PRECISION = 6,
    MOST_PRECISION = 40,
};

static uint32_t add(char *text, uint32_t length, char c)
{
    text[length] = c;
    return length + 1;
}

/* The digit at some place, counted from the first that isn't 0. There are zeros on both sides. */
static char digit_at(const struct real_digits *digits, int32_t place)
{
    return place >= 0 && place < (int32_t)digits->count && place < REAL_MOST_DIGITS
               ? digits->text[place]
               : '0';
}

static uint32_t put_fixed(const struct real_digits *digits, int32_t precision, char *text,
                          uint32_t length)
{
    int32_t place = digits->point > 0 ? 0 : digits->point - 1;

    for (; place < digits->point; place++) {
        length = add(text, length, digit_at(digits, place));
    }
    if (precision > 0) {
        length = add(text, length, '.');
    }
    for (int32_t i = 0; i < precision; i++) {
        length = add(text, length, digit_at(digits, place + i));
    }
    return length;
}

static uint32_t put_with_exponent(const struct real_digits *digits, int32_t precision, char *text,
                                  uint32_t length)
{
    int32_t exponent = digits->count != 0 ? digits->point - 1 : 0;

    length = add(text, length, digit_at(digits, 0));
    if (precision > 0) {
        length = add(text, length, '.');
    }
    for (int32_t i = 1; i <= precision; i++) {
        length = add(text, length, digit_at(digits, i));
    }
    length = add(text, length, 'e');
    length = add(text, length, exponent < 0 ? '-' : '+');
    exponent = exponent < 0 ? -exponent : exponent;
    if (exponent >= 100) {
        length = add(text, length, (char)('0' + (exponent / 100)));
    }
    length = add(text, length, (char)('0' + (exponent / 10 % 10)));
    return add(text, length, (char)('0' + (exponent % 10)));
}

/* Removes zeros at the end of what is after the dot, and perhaps the dot. */
static int32_t without_zeros(const struct real_digits *digits, int32_t first, int32_t precision)
{
    while (precision > 0 && digit_at(digits, first + precision - 1) == '0') {
        precision--;
    }
    return precision;
}

uint32_t output_real(uint64_t bits, char format, int32_t precision, char *text)
{
    struct real_digits digits;
    uint32_t length = 0;

    if (precision < 0) {
        precision = USUAL_PRECISION;
    }
    precision = precision < MOST_PRECISION ? precision : MOST_PRECISION;
    if (bits >> 63 != 0) {
        length = add(text, length, '-');
    }
    if (format == 'f') {
        real_to_digits(bits, precision, true, &digits);
        return put_fixed(&digits, precision, text, length);
    }
    if (format == 'e') {
        real_to_digits(bits, precision + 1, false, &digits);
        return put_with_exponent(&digits, precision, text, length);
    }
    precision = precision > 0 ? precision : 1;
    real_to_digits(bits, precision, false, &digits);
    const int32_t exponent = digits.count != 0 ? digits.point - 1 : 0;
    if (exponent < -4 || exponent >= precision) {
        return put_with_exponent(&digits, without_zeros(&digits, 1, precision - 1), text, length);
    }
    const int32_t after = precision - 1 - exponent;
    return put_fixed(&digits, without_zeros(&digits, exponent + 1, after), text, length);
}
