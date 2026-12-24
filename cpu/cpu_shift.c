/* Format 6: shifts, single bits, and instructions that put a changed copy of one operand in the
   other. */
#include "cpu_private.h"

/* ---- Shifts ---- */

/* The count is a signed byte. The 32016 takes it modulo 32, and keeps its sign. Shifts to the right
   have a count below 0. */
static uint32_t shift_logical(uint32_t value, int32_t count, enum cpu_size size)
{
    return (count >= 0 ? value << (count % 32) : value >> (-count % 32)) & cpu_mask(size);
}

static uint32_t shift_arithmetic(uint32_t value, int32_t count, enum cpu_size size)
{
    if (count >= 0) {
        return shift_logical(value, count, size);
    }
    return (uint32_t)((int32_t)cpu_extend(value, size) >> (-count % 32)) & cpu_mask(size);
}

static uint32_t rotate(uint32_t value, int32_t count, enum cpu_size size)
{
    const uint32_t bits = 8 * (uint32_t)size;
    const uint32_t left = (uint32_t)count % bits;

    if (left == 0) {
        return value;
    }
    return (value << left | value >> (bits - left)) & cpu_mask(size);
}

static void shift(struct cpu *cpu, uint32_t operation, struct cpu_pair pair, enum cpu_size size)
{
    struct cpu_operand operand;
    const int32_t count = (int32_t)cpu_extend(cpu_source(cpu, pair.first, CPU_BYTE), CPU_BYTE);

    cpu_find(cpu, &operand, pair.second, USE_CHANGE, size);
    uint32_t value = cpu_read(cpu, &operand, size);
    switch (operation) {
    case 0x0: /* ROT */
        value = rotate(value, count, size);
        break;
    case 0x1: /* ASH */
        value = shift_arithmetic(value, count, size);
        break;
    default: /* LSH */
        value = shift_logical(value, count, size);
    }
    cpu_write(cpu, &operand, size, value);
}

/* ---- Changed copies ---- */

/* The size of a number, without its sign. The most negative one stays as it is, and sets F. */
static uint32_t absolute(struct cpu *cpu, uint32_t value, enum cpu_size size)
{
    cpu_set_flag(cpu, CPU_FLAG, value == cpu_top_bit(size));
    return (value & cpu_top_bit(size)) != 0 ? 0 - value : value;
}

static void copy_changed(struct cpu *cpu, uint32_t operation, struct cpu_pair pair,
                         enum cpu_size size)
{
    uint32_t value = cpu_source(cpu, pair.first, size);

    switch (operation) {
    case 0x8: /* NEG */
        value = cpu_subtract(cpu, 0, value, 0, size);
        break;
    case 0x9: /* NOT */
        value ^= 1;
        break;
    case 0xC: /* ABS */
        value = absolute(cpu, value, size);
        break;
    default: /* COM */
        value = ~value;
    }
    cpu_result(cpu, pair.second, size, value);
}

/* ADDP and SUBP: numbers with a decimal digit in every four bits. */
static void change_decimal(struct cpu *cpu, bool add, struct cpu_pair pair, enum cpu_size size)
{
    struct cpu_operand operand;
    const uint32_t source = cpu_source(cpu, pair.first, size);

    cpu_find(cpu, &operand, pair.second, USE_CHANGE, size);
    const uint32_t value = cpu_read(cpu, &operand, size);
    cpu_write(cpu, &operand, size,
              add ? cpu_add_decimal(cpu, value, source, size)
                  : cpu_subtract_decimal(cpu, value, source, size));
}

/* ---- Format 6 ---- */

void cpu_format_6(struct cpu *cpu, uint32_t code)
{
    const enum cpu_size size = cpu_size_of(code);
    const uint32_t operation = code >> 2 & 0xF;
    const struct cpu_pair pair = cpu_two_operands(cpu, code >> 6);

    switch (operation) {
    case 0x0: /* ROT */
    case 0x1: /* ASH */
    case 0x5: /* LSH */
        shift(cpu, operation, pair, size);
        break;
    case 0x2: /* CBIT */
    case 0x3: /* CBITI, which other processors can't interrupt */
        cpu_change_bit(cpu, pair, size, BIT_CLEAR);
        break;
    case 0x6: /* SBIT */
    case 0x7: /* SBITI */
        cpu_change_bit(cpu, pair, size, BIT_SET);
        break;
    case 0xE: /* IBIT */
        cpu_change_bit(cpu, pair, size, BIT_INVERT);
        break;
    case 0x8: /* NEG */
    case 0x9: /* NOT */
    case 0xC: /* ABS */
    case 0xD: /* COM */
        copy_changed(cpu, operation, pair, size);
        break;
    case 0xB: /* SUBP */
    case 0xF: /* ADDP */
        change_decimal(cpu, operation == 0xF, pair, size);
        break;
    default:
        cpu->trap = CPU_UNDEFINED;
    }
}
