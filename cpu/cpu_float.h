/* Floating point numbers, as the interpreter works with them. It uses only integers, so the results
   don't depend on the machine that it runs on. */
#ifndef CPU_FLOAT_H
#define CPU_FLOAT_H

#include "cpu_private.h"

/* The exceptions, as the status register numbers them in its lowest three bits. */
enum cpu_float_error {
    FLOAT_GOOD = 0,
    FLOAT_UNDERFLOW = 1,
    FLOAT_OVERFLOW = 2,
    FLOAT_DIVIDE_BY_ZERO = 3,
    FLOAT_ILLEGAL = 4,
    FLOAT_INVALID = 5, /* an infinity or something else that isn't a number, or 0 divided by 0 */
    FLOAT_INEXACT = 6, /* it was rounded */
};

/* A number as it is in registers and memory. A single has only the low half. */
struct cpu_raw {
    uint32_t low;
    uint32_t high;
};

/* A number that has been taken apart. Its size is bits * 2^(exponent - 63), and the highest of the
   bits is 1, unless the number is 0. Those that a result has no room for are kept until it is
   rounded, and the lowest stands for all that are beyond it. */
struct cpu_number {
    bool negative;
    int32_t exponent;
    uint64_t bits;
};

/* cpu_float_parts.c */
/* Takes a number apart. Returns false if it is one of the patterns that aren't numbers here. */
bool cpu_take_apart(struct cpu_number *number, struct cpu_raw raw, bool is_double);
/* Rounds a number and puts it together. Returns false if that is a trap. */
bool cpu_put_together(struct cpu *cpu, struct cpu_raw *raw, struct cpu_number number,
                      bool is_double);
/* Moves the bits so that the highest is 1. */
void cpu_normalise(struct cpu_number *number);
/* Moves bits to the right. If any 1 is lost, the lowest bit becomes 1. */
uint64_t cpu_shift_right(uint64_t bits, uint32_t count);

/* Notes an exception in the status register, and traps if it should. Returns whether the result
   can be used. */
bool cpu_float_error(struct cpu *cpu, enum cpu_float_error error);
/* An instruction begins without one. */
void cpu_float_begin(struct cpu *cpu);

/* cpu_float_operand.c */
void cpu_find_float(struct cpu *cpu, struct cpu_operand *operand, struct cpu_general general,
                    enum cpu_use use, bool is_double);
struct cpu_raw cpu_read_float(const struct cpu *cpu, const struct cpu_operand *operand,
                              bool is_double);
void cpu_write_float(struct cpu *cpu, const struct cpu_operand *operand, bool is_double,
                     struct cpu_raw value);
struct cpu_raw cpu_float_source(struct cpu *cpu, struct cpu_general general, bool is_double);

/* cpu_float_arithmetic.c */
struct cpu_number cpu_float_add(struct cpu_number a, struct cpu_number b, bool round_down);
struct cpu_number cpu_float_multiply(struct cpu_number a, struct cpu_number b);
/* b must not be 0. */
struct cpu_number cpu_float_divide(struct cpu_number a, struct cpu_number b);
/* Returns less than, equal to or more than 0. */
int32_t cpu_float_compare(struct cpu_number a, struct cpu_number b);

/* How the status register says to round. */
enum cpu_rounding {
    ROUND_NEAREST = 0, /* and halves to the even one */
    ROUND_TO_ZERO = 1,
    ROUND_UP = 2,
    ROUND_DOWN = 3,
};

static inline enum cpu_rounding cpu_rounding_of(const struct cpu *cpu)
{
    return (enum cpu_rounding)(cpu->fsr >> 7 & 3);
}

/* Is a number rounded away from zero, if this many of its lowest bits go? */
bool cpu_rounds_away(struct cpu_number number, uint32_t lost, enum cpu_rounding rounding);

#endif
