/* The C library: sines and the others like them. Each function first makes its argument small, and
   then adds up a series. */
#include "library.h"

static const double PI = 3.14159265358979323846;
static const double HALF_PI_HIGH = 1.57079632673412561417;    /* 33 bits, so that some of its */
static const double HALF_PI_LOW = 6.07710050650619224932e-11; /* multiples are exact */

/* The sine of a small angle, and the cosine. */
static double small_sine(double x)
{
    double sum = 1;

    for (int32_t i = 20; i > 0; i -= 2) {
        sum = 1 - (sum * x * x / (i * (i + 1)));
    }
    return x * sum;
}

static double small_cosine(double x)
{
    double sum = 1;

    for (int32_t i = 20; i > 0; i -= 2) {
        sum = 1 - (sum * x * x / (i * (i - 1)));
    }
    return sum;
}

/* The sine of x and some quarters of a circle. */
static double sine(double x, int32_t quarters)
{
    const int32_t count = library_nearest(x / (HALF_PI_HIGH + HALF_PI_LOW));
    const double rest = (x - (count * HALF_PI_HIGH)) - (count * HALF_PI_LOW);

    quarters = (quarters + count) & 3;
    const double size = quarters % 2 == 0 ? small_sine(rest) : small_cosine(rest);
    return quarters >= 2 ? -size : size;
}

/* The angle whose tangent this is, from 0 to 1. */
static double small_angle(double tangent)
{
    double x = tangent;
    double sum = 0;

    /* Half the angle, three times, so that the series is short. */
    for (int32_t i = 0; i < 3; i++) {
        x = x / (1 + library_root(1 + (x * x)));
    }
    for (int32_t i = 21; i > 0; i -= 2) {
        sum = (1.0 / i) - (sum * x * x);
    }
    return 8 * x * sum;
}

static double angle(double tangent)
{
    const double size = tangent < 0 ? -tangent : tangent;
    const double result = size > 1 ? (PI / 2) - small_angle(1 / size) : small_angle(size);

    return tangent < 0 ? -result : result;
}

double lib_sin(const uint32_t *arguments)
{
    return sine(library_real(arguments), 0);
}

double lib_cos(const uint32_t *arguments)
{
    return sine(library_real(arguments), 1);
}

double lib_tan(const uint32_t *arguments)
{
    return lib_sin(arguments) / lib_cos(arguments);
}

double lib_atan(const uint32_t *arguments)
{
    return angle(library_real(arguments));
}

double lib_atan2(const uint32_t *arguments)
{
    const double y = library_real(arguments);
    const double x = library_real(arguments + 2);

    if (x == 0) {
        return y < 0 ? -PI / 2 : (y > 0) * (PI / 2);
    }
    const double result = angle(y / x);
    if (x > 0) {
        return result;
    }
    return y < 0 ? result - PI : result + PI;
}

double lib_asin(const uint32_t *arguments)
{
    const double x = library_real(arguments);

    return x >= 1 || x <= -1 ? x * (PI / 2) : angle(x / library_root(1 - (x * x)));
}

double lib_acos(const uint32_t *arguments)
{
    return (PI / 2) - lib_asin(arguments);
}
