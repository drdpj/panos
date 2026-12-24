/* Takes floating point numbers apart, rounds them and puts them together. */
#include "cpu_float.h"

/* What the two kinds of number are like. */
struct kind {
    uint32_t fraction_bits; /* after the 1 that isn't there */
    int32_t bias;           /* what is added to the exponent */
    int32_t reserved;       /* the highest exponent, which isn't for numbers */
};

static const struct kind single_kind = {.fraction_bits = 23, .bias = 127, .reserved = 255};
static const struct kind double_kind = {.fraction_bits = 52, .bias = 1023, .reserved = 2047};

static const struct kind *kind_of(bool is_double)
{
    return is_double ? &double_kind : &single_kind;
}

/* ---- The status register ---- */

enum {
    STATUS_ERROR = 7,
    STATUS_TRAP_UNDERFLOW = 1u << 3,
    STATUS_UNDERFLOW = 1u << 4,
    STATUS_TRAP_INEXACT = 1u << 5,
    STATUS_INEXACT = 1u << 6,
};

void cpu_float_begin(struct cpu *cpu)
{
    cpu->fsr &= ~(uint32_t)STATUS_ERROR;
}

bool cpu_float_error(struct cpu *cpu, enum cpu_float_error error)
{
    bool traps = true;

    cpu->fsr = (cpu->fsr & ~(uint32_t)STATUS_ERROR) | (uint32_t)error;
    if (error == FLOAT_UNDERFLOW) {
        cpu->fsr |= STATUS_UNDERFLOW;
        traps = (cpu->fsr & STATUS_TRAP_UNDERFLOW) != 0;
    } else if (error == FLOAT_INEXACT) {
        cpu->fsr |= STATUS_INEXACT;
        traps = (cpu->fsr & STATUS_TRAP_INEXACT) != 0;
    }
    if (traps) {
        cpu->trap = CPU_FLOATING_POINT;
    }
    return !traps;
}

/* ---- Bits ---- */

uint64_t cpu_shift_right(uint64_t bits, uint32_t count)
{
    if (count == 0) {
        return bits;
    }
    if (count >= 64) {
        return bits != 0 ? 1 : 0;
    }
    const uint64_t lost = bits << (64 - count);
    return bits >> count | (lost != 0 ? 1 : 0);
}

void cpu_normalise(struct cpu_number *number)
{
    if (number->bits == 0) {
        return;
    }
    while (number->bits >> 63 == 0) {
        number->bits <<= 1;
        number->exponent--;
    }
}

bool cpu_rounds_away(struct cpu_number number, uint32_t lost, enum cpu_rounding rounding)
{
    const uint64_t half = 1ULL << (lost - 1);
    const uint64_t rest = number.bits & ((half << 1) - 1);

    switch (rounding) {
    case ROUND_NEAREST: {
        const bool is_odd = lost < 64 && (number.bits >> lost & 1) != 0;
        return rest > half || (rest == half && is_odd);
    }
    case ROUND_UP:
        return rest != 0 && !number.negative;
    case ROUND_DOWN:
        return rest != 0 && number.negative;
    default:
        return false;
    }
}

/* ---- Taking apart ---- */

bool cpu_take_apart(struct cpu_number *number, struct cpu_raw raw, bool is_double)
{
    const struct kind *kind = kind_of(is_double);
    const uint64_t bits = is_double ? (uint64_t)raw.high << 32 | raw.low : raw.low;
    const uint64_t one = 1ULL << kind->fraction_bits;
    const uint64_t fraction = bits & (one - 1);
    const int32_t exponent = (int32_t)(bits >> kind->fraction_bits) & kind->reserved;

    number->negative = (is_double ? raw.high : raw.low) >> 31 != 0;
    number->exponent = exponent - kind->bias;
    number->bits = 0;
    if (exponent == 0) {
        return fraction == 0;
    }
    number->bits = (one | fraction) << (63 - kind->fraction_bits);
    return exponent != kind->reserved;
}

/* ---- Putting together ---- */

static struct cpu_raw raw_of(uint64_t bits, bool negative, bool is_double)
{
    const uint32_t sign = negative ? 1u << 31 : 0;
    struct cpu_raw raw = {.low = (uint32_t)bits, .high = (uint32_t)(bits >> 32)};

    if (is_double) {
        raw.high |= sign;
    } else {
        raw.low |= sign;
    }
    return raw;
}

bool cpu_put_together(struct cpu *cpu, struct cpu_raw *raw, struct cpu_number number,
                      bool is_double)
{
    const struct kind *kind = kind_of(is_double);
    const uint32_t lost = 63 - kind->fraction_bits;
    const bool is_inexact = (number.bits & ((1ULL << lost) - 1)) != 0;

    *raw = raw_of(0, number.negative, is_double);
    if (number.bits == 0) {
        return true;
    }
    uint64_t bits = number.bits >> lost;
    if (cpu_rounds_away(number, lost, cpu_rounding_of(cpu))) {
        bits++;
    }
    /* The 1 that isn't there adds one to the exponent, and so does a carry into it. */
    const int32_t exponent =
        number.exponent + kind->bias - 1 + (int32_t)(bits >> kind->fraction_bits);
    if (exponent >= kind->reserved) {
        return cpu_float_error(cpu, FLOAT_OVERFLOW);
    }
    if (exponent <= 0) {
        *raw = raw_of(0, false, is_double);
        return cpu_float_error(cpu, FLOAT_UNDERFLOW);
    }
    bits &= (1ULL << kind->fraction_bits) - 1;
    bits |= (uint64_t)(uint32_t)exponent << kind->fraction_bits;
    *raw = raw_of(bits, number.negative, is_double);
    return !is_inexact || cpu_float_error(cpu, FLOAT_INEXACT);
}
