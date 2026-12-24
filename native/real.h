/* Real numbers as the bits of an IEEE double, without any real arithmetic, so that every machine
   makes the same. */
#ifndef REAL_H
#define REAL_H

#include <stdbool.h>
#include <stdint.h>

/* Decimal digits, perhaps with a dot, times a power of 10. The result is the nearest double. */
uint64_t real_from_digits(const uint8_t *digits, uint32_t length, int32_t exponent);
uint64_t real_from_word(int32_t number);
uint32_t real_to_float(uint64_t bits);

enum {
    REAL_MOST_DIGITS = 360,
};

/* A real number's decimal digits, from the first that isn't 0. The sign isn't here. */
struct real_digits {
    char text[REAL_MOST_DIGITS];
    uint32_t count; /* 0 if it is 0 */
    int32_t point;  /* how many digits are before the point. It can be less than 0 */
};

/* Works them out exactly, and rounds them: to some number of digits, or of digits after the
   point. */
void real_to_digits(uint64_t bits, int32_t precision, bool after_point, struct real_digits *digits);
/* What to do with a number that is just between two others. C takes the one whose last digit is
   even, and Acorn's Pascal the one further from 0. */
void real_round_halves_up(bool is_up);

#endif
