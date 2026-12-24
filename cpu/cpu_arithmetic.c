/* The most common instructions: format 4, with two operands of the same length. */
#include "cpu_private.h"

/* Adds, and sets the carry, and the flag F if the sign is wrong. */
uint32_t cpu_add(struct cpu *cpu, uint32_t a, uint32_t b, uint32_t carry, enum cpu_size size)
{
    const uint64_t sum = (uint64_t)a + b + carry;
    const uint32_t result = (uint32_t)sum;

    cpu_set_flag(cpu, CPU_CARRY, sum > cpu_mask(size));
    cpu_set_flag(cpu, CPU_FLAG, ((a ^ result) & (b ^ result) & cpu_top_bit(size)) != 0);
    return result & cpu_mask(size);
}

/* Takes b from a. The carry is a borrow. */
uint32_t cpu_subtract(struct cpu *cpu, uint32_t a, uint32_t b, uint32_t borrow, enum cpu_size size)
{
    const uint32_t result = a - b - borrow;

    cpu_set_flag(cpu, CPU_CARRY, a < (uint64_t)b + borrow);
    cpu_set_flag(cpu, CPU_FLAG, ((a ^ b) & (a ^ result) & cpu_top_bit(size)) != 0);
    return result & cpu_mask(size);
}

/* Two of the flags say that the second is less. */
void cpu_compare(struct cpu *cpu, uint32_t first, uint32_t second, enum cpu_size size)
{
    const uint32_t sign = cpu_top_bit(size);

    cpu_set_flag(cpu, CPU_ZERO, first == second);
    cpu_set_flag(cpu, CPU_LOW, first > second);
    cpu_set_flag(cpu, CPU_NEGATIVE, (first ^ sign) > (second ^ sign));
}

/* Changes the second operand, with the first. */
static void change(struct cpu *cpu, uint32_t operation, struct cpu_pair pair, enum cpu_size size)
{
    struct cpu_operand operand;
    const uint32_t source = cpu_source(cpu, pair.first, size);

    cpu_find(cpu, &operand, pair.second, USE_CHANGE, size);
    uint32_t value = cpu_read(cpu, &operand, size);
    switch (operation) {
    case 0x0: /* ADD */
        value = cpu_add(cpu, value, source, 0, size);
        break;
    case 0x2: /* BIC */
        value &= ~source;
        break;
    case 0x4: /* ADDC */
        value = cpu_add(cpu, value, source, cpu->psr & CPU_CARRY, size);
        break;
    case 0x6: /* OR */
        value |= source;
        break;
    case 0x8: /* SUB */
        value = cpu_subtract(cpu, value, source, 0, size);
        break;
    case 0xA: /* AND */
        value &= source;
        break;
    case 0xC: /* SUBC */
        value = cpu_subtract(cpu, value, source, cpu->psr & CPU_CARRY, size);
        break;
    default: /* XOR */
        value ^= source;
    }
    cpu_write(cpu, &operand, size, value);
}

void cpu_format_4(struct cpu *cpu, uint32_t code)
{
    const enum cpu_size size = cpu_size_of(code);
    const uint32_t operation = code >> 2 & 0xF;
    const struct cpu_pair pair = cpu_two_operands(cpu, code >> 6);

    switch (operation) {
    case 0x1: { /* CMP */
        const uint32_t first = cpu_source(cpu, pair.first, size);
        cpu_compare(cpu, first, cpu_source(cpu, pair.second, size), size);
        break;
    }
    case 0x5: { /* MOV */
        const uint32_t value = cpu_source(cpu, pair.first, size);
        cpu_result(cpu, pair.second, size, value);
        break;
    }
    case 0x9: { /* ADDR */
        const uint32_t address = cpu_find_address(cpu, pair.first);
        cpu_result(cpu, pair.second, size, address);
        break;
    }
    case 0xD: /* TBIT */
        cpu_change_bit(cpu, pair, size, BIT_KEEP);
        break;
    default:
        change(cpu, operation, pair, size);
    }
}
