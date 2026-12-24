/* Format 8: fields whose place is in a register, and help with arrays. */
#include "cpu_private.h"

/* The parts of the first three bytes. */
struct parts {
    enum cpu_size size;
    uint32_t number; /* of a general register */
    struct cpu_pair pair;
};

/* EXT. The length of the field is a displacement, after the operands. */
static void extract(struct cpu *cpu, const struct parts *parts)
{
    struct cpu_operand base;
    struct cpu_operand to;
    const uint32_t offset = cpu->r[parts->number];

    cpu_find(cpu, &base, parts->pair.first, USE_BITS, parts->size);
    cpu_find(cpu, &to, parts->pair.second, USE_WRITE, parts->size);
    const uint32_t length = cpu_next_displacement(cpu);
    cpu_write(cpu, &to, parts->size, cpu_get_field(cpu, &base, offset, length));
}

/* INS */
static void insert(struct cpu *cpu, const struct parts *parts)
{
    struct cpu_operand base;
    const uint32_t value = cpu_source(cpu, parts->pair.first, parts->size);

    cpu_find(cpu, &base, parts->pair.second, USE_BITS, parts->size);
    const uint32_t length = cpu_next_displacement(cpu);
    cpu_put_field(cpu, &base, cpu->r[parts->number], length, value);
}

/* CVTP: the number of a bit, counted from address 0. */
static void number_bit(struct cpu *cpu, const struct parts *parts)
{
    const uint32_t address = cpu_find_address(cpu, parts->pair.first);

    cpu_result(cpu, parts->pair.second, CPU_DOUBLE, (8 * address) + cpu->r[parts->number]);
}

/* CHECK: is a number between two bounds? The upper one is first in memory. The number less the
   lower bound goes in a register. National says that it is only as long as the bounds, but a real
   32016 gives 32 bits of what it gets without signs, and so does this. */
static void check(struct cpu *cpu, const struct parts *parts)
{
    const uint32_t sign = cpu_top_bit(parts->size);
    const uint32_t bounds = cpu_find_address(cpu, parts->pair.first);
    const uint32_t number = cpu_source(cpu, parts->pair.second, parts->size);
    const uint32_t upper = cpu_get(cpu, bounds, parts->size);
    const uint32_t lower = cpu_get(cpu, bounds + (uint32_t)parts->size, parts->size);

    cpu_set_flag(cpu, CPU_FLAG,
                 (number ^ sign) > (upper ^ sign) || (number ^ sign) < (lower ^ sign));
    cpu->r[parts->number] = number - lower;
}

/* INDEX: one step in finding an element of an array with several dimensions. */
static void add_index(struct cpu *cpu, const struct parts *parts)
{
    const uint32_t length = cpu_source(cpu, parts->pair.first, parts->size);
    const uint32_t index = cpu_source(cpu, parts->pair.second, parts->size);

    cpu->r[parts->number] = (cpu->r[parts->number] * (length + 1)) + index;
}

/* FFS: finds the lowest bit that is 1, from a place on. The place is always a byte. If it is
   beyond the number, the bits there are copies of the sign. */
static void find_first_set(struct cpu *cpu, const struct parts *parts)
{
    struct cpu_operand place;
    const uint32_t bits = cpu_extend(cpu_source(cpu, parts->pair.first, parts->size), parts->size);

    cpu_find(cpu, &place, parts->pair.second, USE_CHANGE, CPU_BYTE);
    uint32_t number = cpu_read(cpu, &place, CPU_BYTE);
    while (number < 31 && (bits >> number & 1) == 0) {
        number++;
    }
    const bool found = (bits >> (number < 31 ? number : 31) & 1) != 0;
    cpu_set_flag(cpu, CPU_FLAG, !found);
    cpu_write(cpu, &place, CPU_BYTE, found ? number : 0);
}

void cpu_format_8(struct cpu *cpu, uint32_t code)
{
    const uint32_t operation = (code >> 8 & 4) | (code >> 6 & 3);
    const struct parts parts = {
        .size = cpu_size_of(code >> 8),
        .number = code >> 11 & 7,
        .pair = cpu_two_operands(cpu, code >> 14),
    };

    switch (operation) {
    case 0: /* EXT */
        extract(cpu, &parts);
        break;
    case 1: /* CVTP */
        number_bit(cpu, &parts);
        break;
    case 2: /* INS */
        insert(cpu, &parts);
        break;
    case 3: /* CHECK */
        check(cpu, &parts);
        break;
    case 4: /* INDEX */
        add_index(cpu, &parts);
        break;
    case 5: /* FFS */
        find_first_set(cpu, &parts);
        break;
    case 6: /* MOVSU and MOVUS */
        cpu->trap = CPU_ILLEGAL;
        break;
    default:
        cpu->trap = CPU_UNDEFINED;
    }
}
