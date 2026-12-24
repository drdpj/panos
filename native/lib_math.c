/* The C library: powers, logarithms and roots. lib_angle.c has the angles. The results are right to
   about 15 figures. Each function first makes its argument small, and then adds up a series. */
#include "library.h"

static const double LN_2_HIGH = 6.93147180369123816490e-01;
static const double LN_2_LOW = 1.90821492927058770002e-10;
static const double LN_10 = 2.30258509299404568402;

enum {
    BIAS = 1023,
    FRACTION_BITS = 52,
};

static uint64_t bits_of(double x)
{
    uint64_t bits;

    bytes_copy((uint8_t *)&bits, (const uint8_t *)&x, sizeof bits);
    return bits;
}

static double from_bits(uint64_t bits)
{
    double x;

    bytes_copy((uint8_t *)&x, (const uint8_t *)&bits, sizeof x);
    return x;
}

/* x times a power of 2. */
static double scale(double x, int32_t power)
{
    if (x == 0) {
        return x;
    }
    while (power > BIAS) {
        x *= from_bits((uint64_t)(2 * BIAS) << FRACTION_BITS);
        power -= BIAS;
    }
    while (power <= -BIAS) {
        x *= from_bits((uint64_t)1 << FRACTION_BITS);
        power += BIAS - 1;
    }
    return x * from_bits((uint64_t)(power + BIAS) << FRACTION_BITS);
}

/* Makes x from 0.5 to 1, and gives the power of 2 that was taken out. */
static double take_power(double x, int32_t *power)
{
    const uint64_t bits = bits_of(x);

    *power = x == 0 ? 0 : (int32_t)(bits >> FRACTION_BITS & 2047) - BIAS + 1;
    return x == 0 ? 0 : scale(x, -*power);
}

int32_t library_nearest(double x)
{
    return (int32_t)(x < 0 ? x - 0.5 : x + 0.5);
}

/* ---- Roots, powers and logarithms ---- */

double library_root(double x)
{
    int32_t power;

    if (x <= 0) {
        return 0;
    }
    double part = take_power(x, &power);
    if (power % 2 != 0) {
        part *= 2;
        power--;
    }
    double guess = 0.5 + (0.5 * part);
    for (int32_t i = 0; i < 6; i++) {
        guess = 0.5 * (guess + (part / guess));
    }
    return scale(guess, power / 2);
}

static double exponential(double x)
{
    if (x > 710) {
        return from_bits((uint64_t)2047 << FRACTION_BITS);
    }
    if (x < -746) {
        return 0;
    }
    const int32_t power = library_nearest(x / (LN_2_HIGH + LN_2_LOW));
    const double rest = (x - (power * LN_2_HIGH)) - (power * LN_2_LOW);
    double sum = 1;
    for (int32_t i = 17; i > 0; i--) {
        sum = 1 + (sum * rest / i);
    }
    return scale(sum, power);
}

static double logarithm(double x)
{
    int32_t power;

    if (x <= 0) {
        return -from_bits((uint64_t)2047 << FRACTION_BITS);
    }
    double part = take_power(x, &power);
    if (part < 0.70710678118654752440) {
        part *= 2;
        power--;
    }
    const double ratio = (part - 1) / (part + 1);
    const double square = ratio * ratio;
    double sum = 0;
    for (int32_t i = 23; i > 0; i -= 2) {
        sum = (sum * square) + (1.0 / i);
    }
    return (power * LN_2_HIGH) + ((2 * ratio * sum) + (power * LN_2_LOW));
}

static double raise(double x, double y)
{
    const int32_t whole = y > -1e6 && y < 1e6 ? (int32_t)y : 0;

    if (whole == y) { /* this is exact more often */
        double result = 1;
        double factor = x;
        for (uint32_t n = (uint32_t)(whole < 0 ? -whole : whole); n != 0; n >>= 1) {
            result *= (n & 1) != 0 ? factor : 1;
            factor *= factor;
        }
        return whole < 0 ? 1 / result : result;
    }
    return x > 0 ? exponential(y * logarithm(x)) : 0;
}

/* ---- What programs call ---- */

double lib_sqrt(const uint32_t *arguments)
{
    return library_root(library_real(arguments));
}

double lib_exp(const uint32_t *arguments)
{
    return exponential(library_real(arguments));
}

double lib_log(const uint32_t *arguments)
{
    return logarithm(library_real(arguments));
}

double lib_log10(const uint32_t *arguments)
{
    return logarithm(library_real(arguments)) / LN_10;
}

double lib_pow(const uint32_t *arguments)
{
    return raise(library_real(arguments), library_real(arguments + 2));
}

double lib_sinh(const uint32_t *arguments)
{
    const double e = exponential(library_real(arguments));

    return (e - (1 / e)) / 2;
}

double lib_cosh(const uint32_t *arguments)
{
    const double e = exponential(library_real(arguments));

    return (e + (1 / e)) / 2;
}

double lib_tanh(const uint32_t *arguments)
{
    const double e = exponential(2 * library_real(arguments));

    return library_real(arguments) > 20 ? 1 : (e - 1) / (e + 1);
}

double lib_fabs(const uint32_t *arguments)
{
    return from_bits(bits_of(library_real(arguments)) & ~((uint64_t)1 << 63));
}

double lib_hypot(const uint32_t *arguments)
{
    const double x = library_real(arguments);
    const double y = library_real(arguments + 2);

    return library_root((x * x) + (y * y));
}

double lib_ldexp(const uint32_t *arguments)
{
    return scale(library_real(arguments), (int32_t)arguments[2]);
}

double lib_frexp(const uint32_t *arguments)
{
    int32_t power;
    const double part = take_power(library_real(arguments), &power);

    *(int32_t *)AT(arguments[2]) = power;
    return part;
}

/* The part after the point. The rest goes to an address. */
double lib_modf(const uint32_t *arguments)
{
    const double x = library_real(arguments);
    const int32_t power = (int32_t)(bits_of(x) >> FRACTION_BITS & 2047) - BIAS;
    double whole = x;

    if (power < 0) {
        whole = 0;
    } else if (power < FRACTION_BITS) {
        whole = from_bits(bits_of(x) & ~(((uint64_t)1 << (FRACTION_BITS - power)) - 1));
    }
    bytes_copy(AT(arguments[2]), (const uint8_t *)&whole, sizeof whole);
    return x - whole;
}

/* These two are whole numbers in Acorn's library. */

uint32_t lib_floor(const uint32_t *arguments)
{
    const double x = library_real(arguments);
    const int32_t whole = (int32_t)x;

    return (uint32_t)(whole > x ? whole - 1 : whole);
}

uint32_t lib_ceil(const uint32_t *arguments)
{
    const double x = library_real(arguments);
    const int32_t whole = (int32_t)x;

    return (uint32_t)(whole < x ? whole + 1 : whole);
}
