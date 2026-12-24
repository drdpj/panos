/* Division. Dividing by 0 is a trap, and then nothing has changed. */
#include "cpu_private.h"

/* The parts of a division, as signed numbers of 64 bits, so that the most negative number divided
   by -1 needs no special care. */
struct division {
    int64_t quotient;
    int64_t remainder;
};

/* Rounds towards zero, and the remainder has the sign of the number that was divided. */
static struct division divide_towards_zero(int64_t number, int64_t by)
{
    /* These fit in 32 bits without their signs. A kernel has no procedure to divide longer ones. */
    const uint32_t size = (uint32_t)(number < 0 ? -number : number);
    const uint32_t by_size = (uint32_t)(by < 0 ? -by : by);
    struct division result = {.quotient = size / by_size, .remainder = size % by_size};

    if ((number < 0) != (by < 0)) {
        result.quotient = -result.quotient;
    }
    if (number < 0) {
        result.remainder = -result.remainder;
    }
    return result;
}

/* Rounds down, and the remainder has the sign of the number it was divided by. */
static struct division divide_down(int64_t number, int64_t by)
{
    struct division result = divide_towards_zero(number, by);

    if (result.remainder != 0 && (result.remainder < 0) != (by < 0)) {
        result.quotient--;
        result.remainder += by;
    }
    return result;
}

/* QUO, REM, MOD and DIV. "code" is the same as for format 7. */
void cpu_divide(struct cpu *cpu, uint32_t code)
{
    const enum cpu_size size = cpu_size_of(code);
    const uint32_t operation = code >> 2 & 0xF;
    const struct cpu_pair pair = cpu_two_operands(cpu, code >> 6);
    struct cpu_operand operand;
    const int32_t by = (int32_t)cpu_extend(cpu_source(cpu, pair.first, size), size);

    cpu_find(cpu, &operand, pair.second, USE_CHANGE, size);
    if (by == 0) {
        cpu->trap = CPU_DIVIDE_BY_ZERO;
        return;
    }
    const int32_t number = (int32_t)cpu_extend(cpu_read(cpu, &operand, size), size);
    int64_t value;
    switch (operation) {
    case 0xC: /* QUO */
        value = divide_towards_zero(number, by).quotient;
        break;
    case 0xD: /* REM */
        value = divide_towards_zero(number, by).remainder;
        break;
    case 0xE: /* MOD */
        value = divide_down(number, by).remainder;
        break;
    default: /* DIV */
        value = divide_down(number, by).quotient;
    }
    cpu_write(cpu, &operand, size, (uint32_t)value);
}

/* DEI: divides a number of twice the length, without signs. The remainder replaces its low half
   and the quotient its high half. If the quotient is too long by more than one bit, an early 32016
   gets it wrong. This does the same as that one, as the Guide says it works: a bit at a time, with
   a remainder that has only one more bit than the numbers. */
void cpu_divide_long(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size)
{
    const uint32_t bits = 8 * (uint32_t)size;
    const uint64_t remainder_mask = (2ULL << bits) - 1;
    struct cpu_operand operand;
    const uint32_t by = cpu_source(cpu, pair.first, size);

    cpu_find(cpu, &operand, pair.second, USE_CHANGE, size);
    if (by == 0) {
        cpu->trap = CPU_DIVIDE_BY_ZERO;
        return;
    }
    const struct cpu_long number = cpu_read_long(cpu, &operand, size);
    uint64_t remainder = number.high;
    uint32_t quotient = 0;
    if (remainder >= by) {
        remainder -= by;
    }
    for (uint32_t i = bits; i > 0; i--) {
        remainder = (remainder << 1 | (number.low >> (i - 1) & 1)) & remainder_mask;
        quotient <<= 1;
        if (remainder >= by) {
            remainder -= by;
            quotient |= 1;
        }
    }
    const struct cpu_long result = {.low = (uint32_t)remainder, .high = quotient};
    cpu_write_long(cpu, &operand, size, result);
}
