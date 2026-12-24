/* Format 9: conversions between integers and floating point numbers, and the status register of the
   floating point unit. */
#include "cpu_float.h"

enum {
    LEAST_SINGLE_EXPONENT = -126,
};

/* ---- To floating point ---- */

/* Puts a number in an operand. */
static void put_number(struct cpu *cpu, struct cpu_general general, struct cpu_number number,
                       bool is_double)
{
    struct cpu_operand to;
    struct cpu_raw raw;

    cpu_find_float(cpu, &to, general, USE_WRITE, is_double);
    if (cpu_put_together(cpu, &raw, number, is_double)) {
        cpu_write_float(cpu, &to, is_double, raw);
    }
}

/* MOV from an integer. */
static void from_integer(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size, bool is_double)
{
    const uint32_t value = cpu_extend(cpu_source(cpu, pair.first, size), size);
    const bool negative = value >> 31 != 0;
    struct cpu_number number = {
        .negative = negative,
        .exponent = 63,
        .bits = negative ? 0 - value : value,
    };

    cpu_normalise(&number);
    put_number(cpu, pair.second, number, is_double);
}

/* MOVFL */
static void to_double(struct cpu *cpu, struct cpu_pair pair)
{
    struct cpu_number number;
    const struct cpu_raw raw = cpu_float_source(cpu, pair.first, false);

    if (!cpu_take_apart(&number, raw, false)) {
        (void)cpu_float_error(cpu, FLOAT_INVALID);
        return;
    }
    put_number(cpu, pair.second, number, true);
}

/* MOVLF. The unit looks only at the exponent, to see whether it is too large or too small. So an
   infinity is an overflow, and 0 is an underflow. That gives a 0 with the same sign, but any other
   number that is too small gives one without. */
static void to_single(struct cpu *cpu, struct cpu_pair pair)
{
    struct cpu_operand to;
    struct cpu_number number;
    const struct cpu_raw raw = cpu_float_source(cpu, pair.first, true);

    if (!cpu_take_apart(&number, raw, true) && number.bits != 0) {
        (void)cpu_float_error(cpu, FLOAT_OVERFLOW);
        return;
    }
    if (number.bits != 0 && number.exponent >= LEAST_SINGLE_EXPONENT) {
        put_number(cpu, pair.second, number, false);
        return;
    }
    const uint32_t sign = number.bits == 0 ? raw.high & 1u << 31 : 0;
    const struct cpu_raw zero = {.low = sign, .high = 0};
    cpu_find_float(cpu, &to, pair.second, USE_WRITE, false);
    if (cpu_float_error(cpu, FLOAT_UNDERFLOW)) {
        cpu_write_float(cpu, &to, false, zero);
    }
}

/* ---- To integers ---- */

/* Rounds a number to an integer, which has no sign here. Anything too large for 32 bits becomes
   the largest number. */
static uint64_t integer_part(struct cpu_number number, enum cpu_rounding rounding, bool *inexact)
{
    *inexact = false;
    if (number.bits == 0) {
        return 0;
    }
    if (number.exponent >= 32) {
        return UINT64_MAX;
    }
    if (number.exponent < 0) {
        /* It is less than 1. Make its highest bit the one after the point, or further on. */
        number.bits = cpu_shift_right(number.bits, (uint32_t)(-number.exponent));
        number.exponent = 0;
    }
    const uint32_t lost = 63 - (uint32_t)number.exponent;
    *inexact = (number.bits & ((1ULL << lost) - 1)) != 0;
    return (number.bits >> lost) + (cpu_rounds_away(number, lost, rounding) ? 1 : 0);
}

/* ROUND, TRUNC and FLOOR. The rounding in the status register doesn't matter to these. */
static void to_integer(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size, bool is_double,
                       enum cpu_rounding rounding)
{
    struct cpu_operand to;
    struct cpu_number number;
    bool inexact;
    const struct cpu_raw raw = cpu_float_source(cpu, pair.first, is_double);

    cpu_find(cpu, &to, pair.second, USE_WRITE, size);
    if (!cpu_take_apart(&number, raw, is_double)) {
        (void)cpu_float_error(cpu, FLOAT_INVALID);
        return;
    }
    const uint64_t value = integer_part(number, rounding, &inexact);
    const uint64_t largest = (uint64_t)cpu_top_bit(size) - (number.negative ? 0 : 1);
    if (value > largest) {
        (void)cpu_float_error(cpu, FLOAT_OVERFLOW);
        return;
    }
    if (!inexact || cpu_float_error(cpu, FLOAT_INEXACT)) {
        cpu_write(cpu, &to, size, number.negative ? 0 - (uint32_t)value : (uint32_t)value);
    }
}

/* ---- Format 9 ---- */

void cpu_format_9(struct cpu *cpu, uint32_t code)
{
    enum {
        STATUS_BITS = 0xFFFF,
    };
    const enum cpu_size size = cpu_size_of(code);
    const bool is_double = (code & 4) == 0;
    const uint32_t operation = code >> 3 & 7;
    const struct cpu_pair pair = cpu_two_operands(cpu, code >> 6);

    if (operation == 1) { /* LFSR */
        cpu->fsr = cpu_source(cpu, pair.first, CPU_DOUBLE) & STATUS_BITS;
        return;
    }
    if (operation == 6) { /* SFSR */
        cpu_result(cpu, pair.second, CPU_DOUBLE, cpu->fsr);
        return;
    }
    cpu_float_begin(cpu);
    switch (operation) {
    case 0: /* MOV */
        from_integer(cpu, pair, size, is_double);
        break;
    case 2: /* MOVLF */
        to_single(cpu, pair);
        break;
    case 3: /* MOVFL */
        to_double(cpu, pair);
        break;
    case 4: /* ROUND */
        to_integer(cpu, pair, size, is_double, ROUND_NEAREST);
        break;
    case 5: /* TRUNC */
        to_integer(cpu, pair, size, is_double, ROUND_TO_ZERO);
        break;
    default: /* FLOOR */
        to_integer(cpu, pair, size, is_double, ROUND_DOWN);
    }
}
