/* Arithmetic on floating point numbers that have been taken apart. A result has more bits than
   there will be room for, and isn't rounded yet. The lowest 11 bits of the operands are 0. */
#include "cpu_float.h"

/* ---- Comparing ---- */

/* Compares the sizes of two numbers, without their signs. */
static int32_t compare_sizes(struct cpu_number a, struct cpu_number b)
{
    if (a.bits == 0 || b.bits == 0) {
        return (a.bits != 0 ? 1 : 0) - (b.bits != 0 ? 1 : 0);
    }
    if (a.exponent != b.exponent) {
        return a.exponent < b.exponent ? -1 : 1;
    }
    if (a.bits != b.bits) {
        return a.bits < b.bits ? -1 : 1;
    }
    return 0;
}

int32_t cpu_float_compare(struct cpu_number a, struct cpu_number b)
{
    if (a.bits == 0 && b.bits == 0) {
        return 0;
    }
    if (a.negative != b.negative) {
        return a.negative ? -1 : 1;
    }
    return a.negative ? compare_sizes(b, a) : compare_sizes(a, b);
}

/* ---- Adding ---- */

/* If the sum is 0, it is negative only when rounding down, or if both numbers were. */
struct cpu_number cpu_float_add(struct cpu_number a, struct cpu_number b, bool round_down)
{
    if (compare_sizes(a, b) < 0) {
        const struct cpu_number larger = b;

        b = a;
        a = larger;
    }
    if (b.bits == 0) {
        if (a.bits == 0) {
            a.negative = a.negative == b.negative ? a.negative : round_down;
        }
        return a;
    }
    /* One bit of room, for a carry. */
    a.bits >>= 1;
    b.bits = cpu_shift_right(b.bits, 1 + (uint32_t)(a.exponent - b.exponent));
    a.bits = a.negative == b.negative ? a.bits + b.bits : a.bits - b.bits;
    a.exponent++;
    if (a.bits == 0) {
        a.negative = round_down;
    }
    cpu_normalise(&a);
    return a;
}

/* ---- Multiplying ---- */

/* The upper 64 bits of a product. If anything below them isn't 0, the lowest is 1. */
static uint64_t multiply_high(uint64_t a, uint64_t b)
{
    const uint64_t a_low = (uint32_t)a;
    const uint64_t a_high = a >> 32;
    const uint64_t b_low = (uint32_t)b;
    const uint64_t b_high = b >> 32;
    const uint64_t low = a_low * b_low;
    const uint64_t middle = (a_high * b_low) + (low >> 32);
    const uint64_t other = (a_low * b_high) + (uint32_t)middle;
    const uint64_t high = (a_high * b_high) + (middle >> 32) + (other >> 32);
    const bool rest = (uint32_t)low != 0 || (uint32_t)other != 0;

    return high | (rest ? 1 : 0);
}

struct cpu_number cpu_float_multiply(struct cpu_number a, struct cpu_number b)
{
    struct cpu_number result = {
        .negative = a.negative != b.negative,
        .exponent = a.exponent + b.exponent + 1,
        .bits = multiply_high(a.bits, b.bits),
    };

    cpu_normalise(&result);
    return result;
}

/* ---- Dividing ---- */

struct cpu_number cpu_float_divide(struct cpu_number a, struct cpu_number b)
{
    const uint64_t by = b.bits >> 1; /* so that there is room to double what is left */
    uint64_t left = a.bits >> 1;
    struct cpu_number result = {
        .negative = a.negative != b.negative,
        .exponent = a.exponent - b.exponent,
        .bits = 0,
    };

    if (a.bits == 0) {
        return result;
    }
    for (int i = 0; i < 64; i++) {
        result.bits <<= 1;
        if (left >= by) {
            left -= by;
            result.bits |= 1;
        }
        left <<= 1;
    }
    result.bits |= left != 0 ? 1 : 0;
    cpu_normalise(&result);
    return result;
}
