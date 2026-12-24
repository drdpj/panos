/* Arithmetic on packed decimal numbers, which have a digit in every four bits. The carry is always
   taken in and given back, so that longer numbers can be done in parts. */
#include "cpu_private.h"

uint32_t cpu_add_decimal(struct cpu *cpu, uint32_t a, uint32_t b, enum cpu_size size)
{
    uint32_t carry = cpu->psr & CPU_CARRY;
    uint32_t result = 0;

    for (uint32_t shift = 0; shift < 8 * (uint32_t)size; shift += 4) {
        uint32_t digit = (a >> shift & 0xF) + (b >> shift & 0xF) + carry;

        carry = digit > 9 ? 1 : 0;
        digit -= 10 * carry;
        result |= (digit & 0xF) << shift;
    }
    cpu_set_flag(cpu, CPU_CARRY, carry != 0);
    cpu_set_flag(cpu, CPU_FLAG, false);
    return result;
}

/* Takes b from a. */
uint32_t cpu_subtract_decimal(struct cpu *cpu, uint32_t a, uint32_t b, enum cpu_size size)
{
    uint32_t borrow = cpu->psr & CPU_CARRY;
    uint32_t result = 0;

    for (uint32_t shift = 0; shift < 8 * (uint32_t)size; shift += 4) {
        const uint32_t from = a >> shift & 0xF;
        const uint32_t take = (b >> shift & 0xF) + borrow;

        borrow = from < take ? 1 : 0;
        result |= ((from + (10 * borrow) - take) & 0xF) << shift;
    }
    cpu_set_flag(cpu, CPU_CARRY, borrow != 0);
    cpu_set_flag(cpu, CPU_FLAG, false);
    return result;
}
