/* Format 7: multiplying, short blocks, fields whose place is known, and longer copies of short
   numbers. The divisions are in cpu_divide.c. */
#include "cpu_private.h"

/* ---- Numbers of twice the length ---- */

struct cpu_long cpu_read_long(const struct cpu *cpu, const struct cpu_operand *operand,
                              enum cpu_size size)
{
    struct cpu_long value;

    if (operand->place == PLACE_REGISTER) {
        value.low = cpu->r[operand->number] & cpu_mask(size);
        value.high = cpu->r[operand->number ^ 1] & cpu_mask(size);
        return value;
    }
    value.low = cpu_get(cpu, operand->address, size);
    value.high = cpu_get(cpu, operand->address + (uint32_t)size, size);
    return value;
}

void cpu_write_long(struct cpu *cpu, const struct cpu_operand *operand, enum cpu_size size,
                    struct cpu_long value)
{
    struct cpu_operand high = *operand;

    high.number ^= 1;
    high.address += (uint32_t)size;
    cpu_write(cpu, operand, size, value.low);
    cpu_write(cpu, &high, size, value.high);
}

/* ---- Multiplying ---- */

static void multiply(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size)
{
    struct cpu_operand operand;
    const uint32_t by = cpu_source(cpu, pair.first, size);

    cpu_find(cpu, &operand, pair.second, USE_CHANGE, size);
    cpu_write(cpu, &operand, size, cpu_read(cpu, &operand, size) * by);
}

/* MEI: the whole product, without signs. */
static void multiply_long(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size)
{
    struct cpu_operand operand;
    const uint64_t by = cpu_source(cpu, pair.first, size);

    cpu_find(cpu, &operand, pair.second, USE_CHANGE, size);
    const uint64_t product = by * cpu_read(cpu, &operand, size);
    const struct cpu_long result = {
        .low = (uint32_t)product & cpu_mask(size),
        .high = (uint32_t)(product >> (8 * (uint32_t)size)) & cpu_mask(size),
    };
    cpu_write_long(cpu, &operand, size, result);
}

/* ---- Blocks ---- */

/* MOVM and CMPM, for up to 16 bytes. The length is a displacement, and it is how far the last
   element is from the first. The 32016 uses only its lowest four bits. */
static void do_block(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size, bool compare)
{
    const uint32_t first = cpu_find_address(cpu, pair.first);
    const uint32_t second = cpu_find_address(cpu, pair.second);
    const uint32_t last = cpu_next_displacement(cpu) & 0xF;

    for (uint32_t i = 0; i <= last; i += size) {
        const uint32_t value = cpu_get(cpu, first + i, size);

        if (!compare) {
            cpu_put(cpu, second + i, size, value);
            continue;
        }
        cpu_compare(cpu, value, cpu_get(cpu, second + i, size), size);
        if ((cpu->psr & CPU_ZERO) == 0) {
            return;
        }
    }
}

/* ---- Fields ---- */

/* A byte after the operands says where the field is: 3 bits for its offset, and 5 for its length
   less one. */
static void insert_field(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size)
{
    struct cpu_operand base;
    const uint32_t value = cpu_source(cpu, pair.first, size);

    cpu_find(cpu, &base, pair.second, USE_BITS, size);
    const uint32_t place = cpu_next_byte(cpu);
    cpu_put_field(cpu, &base, place >> 5, (place & 31) + 1, value);
}

static void extract_field(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size)
{
    struct cpu_operand base;
    struct cpu_operand to;

    cpu_find(cpu, &base, pair.first, USE_BITS, size);
    cpu_find(cpu, &to, pair.second, USE_WRITE, size);
    const uint32_t place = cpu_next_byte(cpu);
    cpu_write(cpu, &to, size, cpu_get_field(cpu, &base, place >> 5, (place & 31) + 1));
}

/* ---- Format 7 ---- */

/* MOVX and MOVZ: copies a number to a longer one. */
static void lengthen(struct cpu *cpu, struct cpu_pair pair, enum cpu_size from, enum cpu_size to,
                     bool is_signed)
{
    const uint32_t value = cpu_source(cpu, pair.first, from);

    cpu_result(cpu, pair.second, to, is_signed ? cpu_extend(value, from) : value);
}

void cpu_format_7(struct cpu *cpu, uint32_t code)
{
    const enum cpu_size size = cpu_size_of(code);
    const uint32_t operation = code >> 2 & 0xF;

    if (operation >= 0xC) {
        cpu_divide(cpu, code);
        return;
    }
    const struct cpu_pair pair = cpu_two_operands(cpu, code >> 6);
    switch (operation) {
    case 0x0: /* MOVM */
    case 0x1: /* CMPM */
        do_block(cpu, pair, size, operation == 1);
        break;
    case 0x2: /* INSS */
        insert_field(cpu, pair, size);
        break;
    case 0x3: /* EXTS */
        extract_field(cpu, pair, size);
        break;
    case 0x4: /* MOVXBW */
    case 0x5: /* MOVZBW */
        lengthen(cpu, pair, CPU_BYTE, CPU_WORD, operation == 4);
        break;
    case 0x6: /* MOVZBD and MOVZWD */
    case 0x7: /* MOVXBD and MOVXWD */
        lengthen(cpu, pair, size, CPU_DOUBLE, operation == 7);
        break;
    case 0x8: /* MUL */
        multiply(cpu, pair, size);
        break;
    case 0x9: /* MEI */
        multiply_long(cpu, pair, size);
        break;
    case 0xB: /* DEI */
        cpu_divide_long(cpu, pair, size);
        break;
    default:
        cpu->trap = CPU_UNDEFINED;
    }
}
