/* Real numbers as bits. */
#include "real.h"
#include <stdbool.h>

enum {
    WORDS = 72, /* of 32 bits. The largest double has 1024 bits, and the smallest need 1074 more */
    FRACTION_WORDS = 36, /* this many are after the point */
    BIAS = 1023,
    FRACTION_BITS = 52,
    MOST_EXPONENT = 330,
};

/* A large number. The lowest word is first. */
struct large {
    uint32_t words[WORDS];
};

static void multiply(struct large *number, uint32_t by, uint32_t add)
{
    uint64_t carry = add;

    for (uint32_t i = FRACTION_WORDS; i < WORDS; i++) {
        carry += (uint64_t)number->words[i] * by;
        number->words[i] = (uint32_t)carry;
        carry >>= 32;
    }
}

/* Divides by 10. What is left over is lost, but the lowest bit says that there was something. */
static void divide_by_ten(struct large *number)
{
    uint32_t left = 0;

    for (uint32_t i = WORDS; i > 0; i--) {
        /* Half a word at a time, as the processor may have no 64-bit division. */
        const uint32_t high = left << 16 | number->words[i - 1] >> 16;
        const uint32_t low = (high % 10) << 16 | (number->words[i - 1] & 0xFFFF);

        number->words[i - 1] = (high / 10) << 16 | (low / 10);
        left = low % 10;
    }
    number->words[0] |= left != 0 ? 1 : 0;
}

static bool get_bit(const struct large *number, int32_t bit)
{
    return bit >= 0 && (number->words[bit / 32] >> (bit % 32) & 1) != 0;
}

/* The 53 bits from the highest one, rounded, and where that one is. */
static uint64_t to_double(const struct large *number)
{
    int32_t top = (WORDS * 32) - 1;

    while (top >= 0 && !get_bit(number, top)) {
        top--;
    }
    if (top < 0) {
        return 0;
    }
    uint64_t bits = 0;
    for (int32_t i = 0; i <= FRACTION_BITS; i++) {
        bits = bits << 1 | (get_bit(number, top - i) ? 1 : 0);
    }
    bool rest = false;
    for (int32_t i = 0; i < top - FRACTION_BITS - 1; i++) {
        rest |= get_bit(number, i);
    }
    if (get_bit(number, top - FRACTION_BITS - 1) && (rest || (bits & 1) != 0)) {
        bits++;
    }
    const int32_t exponent = top - (FRACTION_WORDS * 32) + BIAS;
    if (exponent <= 0) {
        return 0; /* too small */
    }
    if (exponent >= 2047) {
        return (uint64_t)2047 << FRACTION_BITS;
    }
    /* The highest bit adds 1 to the exponent, and so does a carry from the rounding. */
    return ((uint64_t)(exponent - 1) << FRACTION_BITS) + bits;
}

uint64_t real_from_digits(const uint8_t *digits, uint32_t length, int32_t exponent)
{
    static struct large number;
    bool after_dot = false;

    number = (struct large){0};
    for (uint32_t i = 0; i < length; i++) {
        if (digits[i] == '.') {
            after_dot = true;
        } else if (digits[i] >= '0' && digits[i] <= '9' && number.words[WORDS - 2] == 0) {
            multiply(&number, 10, digits[i] - '0');
            exponent -= after_dot ? 1 : 0;
        }
    }
    if (exponent > MOST_EXPONENT) {
        return (uint64_t)2047 << FRACTION_BITS;
    }
    if (exponent < -MOST_EXPONENT) {
        return 0;
    }
    for (; exponent > 0; exponent--) {
        multiply(&number, 10, 0);
    }
    for (; exponent < 0; exponent++) {
        divide_by_ten(&number);
    }
    return to_double(&number);
}

uint64_t real_from_word(int32_t number)
{
    static struct large large;
    const uint32_t size = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;

    large = (struct large){0};
    large.words[FRACTION_WORDS] = size;
    return to_double(&large) | (number < 0 ? (uint64_t)1 << 63 : 0);
}

uint32_t real_to_float(uint64_t bits)
{
    enum {
        LOST = FRACTION_BITS - 23,
        FLOAT_BIAS = 127,
    };

    const uint32_t sign = (uint32_t)(bits >> 32) & 0x80000000u;
    const int32_t exponent = (int32_t)(bits >> FRACTION_BITS & 2047) - BIAS + FLOAT_BIAS;
    const uint64_t half = (uint64_t)1 << (LOST - 1);
    const uint64_t rest = bits & ((half << 1) - 1);

    if (exponent <= 0) {
        return sign;
    }
    if (exponent >= 255) {
        return sign | 0x7F800000u;
    }
    uint32_t result = (uint32_t)exponent << 23 | ((uint32_t)(bits >> LOST) & 0x7FFFFF);
    if (rest > half || (rest == half && (result & 1) != 0)) {
        result++;
    }
    return sign | result;
}

/* ---- To decimal ---- */

/* Divides by 10, and returns what is left over. Only what is before the point counts. */
static uint32_t take_last_digit(struct large *number)
{
    uint32_t left = 0;

    for (uint32_t i = WORDS; i > FRACTION_WORDS; i--) {
        const uint32_t high = left << 16 | number->words[i - 1] >> 16;
        const uint32_t low = (high % 10) << 16 | (number->words[i - 1] & 0xFFFF);

        number->words[i - 1] = (high / 10) << 16 | (low / 10);
        left = low % 10;
    }
    return left;
}

/* Multiplies what is after the point by 10, and returns what goes past it. */
static uint32_t take_next_digit(struct large *number)
{
    uint64_t carry = 0;

    for (uint32_t i = 0; i < FRACTION_WORDS; i++) {
        carry += (uint64_t)number->words[i] * 10;
        number->words[i] = (uint32_t)carry;
        carry >>= 32;
    }
    return (uint32_t)carry;
}

static bool is_zero(const struct large *number, uint32_t from, uint32_t to)
{
    for (uint32_t i = from; i < to; i++) {
        if (number->words[i] != 0) {
            return false;
        }
    }
    return true;
}

static void add_digit(struct real_digits *digits, uint32_t digit)
{
    if (digits->count == 0 && digit == 0) {
        digits->point--;
    } else if (digits->count < REAL_MOST_DIGITS) {
        digits->text[digits->count] = (char)('0' + digit);
        digits->count++;
    }
}

/* The digits before the point come out in the wrong order. */
static void add_whole_part(struct real_digits *digits, struct large *number)
{
    char backwards[REAL_MOST_DIGITS];
    uint32_t count = 0;

    while (!is_zero(number, FRACTION_WORDS, WORDS)) {
        backwards[count] = (char)take_last_digit(number);
        count++;
    }
    digits->point = (int32_t)count;
    for (; count > 0; count--) {
        add_digit(digits, (uint32_t)backwards[count - 1]);
    }
}

/* Adds 1 to the last digit that is kept. */
static void round_up(struct real_digits *digits)
{
    uint32_t i = digits->count;

    while (i > 0 && digits->text[i - 1] == '9') {
        digits->text[i - 1] = '0';
        i--;
    }
    if (i > 0) {
        digits->text[i - 1]++;
        return;
    }
    digits->text[0] = '1'; /* it was all nines, or nothing */
    digits->count = digits->count != 0 ? digits->count : 1;
    digits->point++;
}

static void put_bits(struct large *number, uint64_t bits)
{
    const int32_t exponent = (int32_t)(bits >> FRACTION_BITS & 2047);
    const uint64_t fraction = (bits & (((uint64_t)1 << FRACTION_BITS) - 1)) | (uint64_t)1
                                                                                  << FRACTION_BITS;

    *number = (struct large){0};
    if (exponent == 0) {
        return;
    }
    for (int32_t i = 0; i <= FRACTION_BITS; i++) {
        const int32_t bit = (FRACTION_WORDS * 32) + exponent - BIAS - FRACTION_BITS + i;

        if ((fraction >> i & 1) != 0 && bit >= 0) {
            number->words[bit / 32] |= 1u << (bit % 32);
        }
    }
}

static bool halves_go_up;

void real_round_halves_up(bool is_up)
{
    halves_go_up = is_up;
}

void real_to_digits(uint64_t bits, int32_t precision, bool after_point, struct real_digits *digits)
{
    static struct large number;

    *digits = (struct real_digits){0};
    put_bits(&number, bits);
    if (is_zero(&number, 0, WORDS)) {
        return;
    }
    add_whole_part(digits, &number);
    int32_t wanted = after_point ? digits->point + precision : precision;
    while ((int32_t)digits->count < wanted && !is_zero(&number, 0, FRACTION_WORDS)) {
        add_digit(digits, take_next_digit(&number));
        wanted = after_point ? digits->point + precision : precision;
    }
    if (wanted < 0 || (int32_t)digits->count < wanted) {
        digits->count = wanted < 0 ? 0 : digits->count;
        return;
    }
    /* The next digit, and whether there is anything after it, decide how to round. */
    uint32_t next = 0;
    bool rest = false;
    if ((int32_t)digits->count > wanted) {
        next = (uint32_t)(digits->text[wanted] - '0');
        for (uint32_t i = (uint32_t)wanted + 1; i < digits->count; i++) {
            rest |= digits->text[i] != '0';
        }
        digits->count = (uint32_t)wanted;
    } else {
        next = take_next_digit(&number);
    }
    rest |= !is_zero(&number, 0, FRACTION_WORDS);
    const bool is_odd = halves_go_up || (wanted > 0 && ((digits->text[wanted - 1] - '0') & 1) != 0);
    if (next > 5 || (next == 5 && (rest || is_odd))) {
        round_up(digits);
    }
}
