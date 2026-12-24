/* Single bits, and fields of up to 32 of them. A bit is found by its distance from the lowest bit
   of an operand. In memory that can be anywhere, before or after. */
#include "cpu_private.h"

/* The byte that has a bit in it. The number of the bit is signed. */
static uint32_t byte_of_bit(uint32_t address, uint32_t offset)
{
    return address + (uint32_t)((int32_t)offset >> 3);
}

static uint32_t changed(uint32_t value, uint32_t bit, enum cpu_bit_action action)
{
    switch (action) {
    case BIT_CLEAR:
        return value & ~bit;
    case BIT_SET:
        return value | bit;
    case BIT_INVERT:
        return value ^ bit;
    default:
        return value;
    }
}

/* Copies a bit to the flag F, and then changes it. The first operand says which bit, and the
   second is where to count from. */
void cpu_change_bit(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size,
                    enum cpu_bit_action action)
{
    struct cpu_operand base;
    const uint32_t offset = cpu_extend(cpu_source(cpu, pair.first, size), size);
    uint32_t bit = 1u << (offset & 31);

    cpu_find(cpu, &base, pair.second, USE_BITS, size);
    if (base.place == PLACE_REGISTER) {
        uint32_t *value = &cpu->r[base.number];

        cpu_set_flag(cpu, CPU_FLAG, (*value & bit) != 0);
        *value = changed(*value, bit, action);
        return;
    }
    const uint32_t address = byte_of_bit(base.address, offset);
    const uint32_t value = cpu_get(cpu, address, CPU_BYTE);
    bit = 1u << (offset & 7);
    cpu_set_flag(cpu, CPU_FLAG, (value & bit) != 0);
    if (action != BIT_KEEP) {
        cpu_put(cpu, address, CPU_BYTE, changed(value, bit, action));
    }
}

/* ---- Fields ---- */

/* The lowest bits, up to 32 of them. */
static uint32_t low_bits(uint32_t length)
{
    return length >= 32 ? 0xFFFFFFFFu : (1u << length) - 1;
}

/* A field in memory can reach only four bytes. If a long one doesn't begin at the start of a byte,
   some of it is missing. The same is true at the end of a register. The rest of the field is copies
   of the last bit that there is. */
uint32_t cpu_get_field(struct cpu *cpu, const struct cpu_operand *base, uint32_t offset,
                       uint32_t length)
{
    if (base->place == PLACE_REGISTER) {
        const int32_t value = (int32_t)cpu->r[base->number];

        return (uint32_t)(value >> (offset & 31)) & low_bits(length);
    }
    const int32_t bits = (int32_t)cpu_get_double(cpu, byte_of_bit(base->address, offset));
    return (uint32_t)(bits >> (offset & 7)) & low_bits(length);
}

void cpu_put_field(struct cpu *cpu, const struct cpu_operand *base, uint32_t offset,
                   uint32_t length, uint32_t value)
{
    if (base->place == PLACE_REGISTER) {
        const uint32_t mask = low_bits(length) << (offset & 31);
        uint32_t *to = &cpu->r[base->number];

        *to = (*to & ~mask) | (value << (offset & 31) & mask);
        return;
    }
    const uint32_t mask = low_bits(length) << (offset & 7);
    const uint32_t address = byte_of_bit(base->address, offset);
    const uint32_t bits = cpu_get_double(cpu, address);
    cpu_put(cpu, address, CPU_DOUBLE, (bits & ~mask) | (value << (offset & 7) & mask));
}
