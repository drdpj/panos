/* Making AArch64 code. */
#include "a64_code.h"

const uint8_t a64_registers[] = {0, 1, 2, 3, 4, 5, 6, 7, 19, 20, 21, 22, 23, 24, 25, 26};

void a64_code(uint32_t instruction)
{
    object_add_code_word(instruction);
}

/* An instruction has 16 bits of a number. The rest are all 0, or all 1. */
void a64_number(uint32_t to, int32_t number)
{
    const uint32_t bits = (uint32_t)number;
    const uint32_t high = bits >> 16;
    const uint32_t low = bits & 0xFFFF;

    if (high == 0xFFFF) {
        a64_code(0x12800000 | (~low & 0xFFFF) << 5 | to);
    } else if (low == 0 && high != 0) {
        a64_code(0x52A00000 | high << 5 | to);
    } else {
        a64_code(0x52800000 | low << 5 | to);
        if (high != 0) {
            a64_code(0x72A00000 | high << 5 | to);
        }
    }
}

void a64_symbol(uint32_t to, uint32_t symbol, int32_t more)
{
    const uint32_t bits = (uint32_t)more;

    object_add_change(SECTION_CODE, object_code_size(), symbol, CHANGE_WORD_A64);
    a64_code(0x52800000 | (bits & 0xFFFF) << 5 | to);
    a64_code(0x72A00000 | (bits >> 16) << 5 | to);
}

/* An instruction has 12 bits, and they can be moved up by 12. */
void a64_add_number(uint32_t to, uint32_t from, int32_t number)
{
    enum {
        MOVED_UP = 1 << 22,
    };

    const uint32_t code = number < 0 ? 0xD1000000 : 0x91000000;
    const uint32_t size = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    const uint32_t low = size & 0xFFF;
    const uint32_t high = size >> 12;

    if (high > 0xFFF) {
        native_fail("something is too large for this processor");
        return;
    }
    if (high != 0) {
        a64_code(code | MOVED_UP | high << 10 | from << 5 | to);
        from = to;
    }
    if (low != 0 || (high == 0 && to != from)) {
        a64_code(code | low << 10 | from << 5 | to);
    }
}

/* Finds a register with a whole address, and a distance from it. */
static uint32_t find_place(const struct operand *place, int32_t *offset)
{
    const uint32_t add_word = 0x8B204000; /* the second register has 32 bits */

    *offset = place->number;
    if (place->kind == IN_FRAME) {
        return A64_FRAME;
    }
    if (place->kind == IN_MEMORY) {
        a64_symbol(A64_SCRATCH, place->symbol, place->number);
        a64_code(add_word | A64_SCRATCH << 16 | A64_BASE << 5 | A64_SCRATCH);
        *offset = 0;
    } else {
        a64_code(add_word | (uint32_t)a64_registers[place->reg] << 16 | A64_BASE << 5 |
                 A64_SCRATCH);
    }
    return A64_SCRATCH;
}

void a64_transfer(uint32_t code, uint32_t scale, uint32_t reg, const struct operand *place)
{
    enum {
        COUNTS_UNITS = 1
            << 24, /* without this bit, the distance is in bytes, and can be negative */
    };

    int32_t offset = 0;
    uint32_t base = find_place(place, &offset);

    if (offset >= 0 && offset < 4096 << scale && offset % (1 << scale) == 0) {
        a64_code(code | (uint32_t)offset >> scale << 10 | base << 5 | reg);
        return;
    }
    if (offset < -256 || offset > 255) {
        a64_add_number(A64_SCRATCH, base, offset);
        base = A64_SCRATCH;
        offset = 0;
    }
    a64_code((code & ~(uint32_t)COUNTS_UNITS) | ((uint32_t)offset & 0x1FF) << 12 | base << 5 | reg);
}

uint32_t a64_register(const struct operand *operand)
{
    const uint32_t load_word = 0xB9400000;

    if (operand->kind == IN_REGISTER) {
        return a64_registers[operand->reg];
    }
    if (operand->kind == IS_NUMBER) {
        if (operand->number == 0) {
            return A64_ZERO;
        }
        a64_number(A64_SCRATCH, operand->number);
    } else {
        a64_transfer(load_word, 2, A64_SCRATCH, operand);
    }
    return A64_SCRATCH;
}
