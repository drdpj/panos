/* AArch64: real numbers. */
#include "a64_code.h"

const uint32_t target_real_registers = 8;

enum {
    SPARE = 16, /* a register for real numbers, for use within one operation */
};

void target_load_real(uint32_t to, enum type type, const struct operand *from)
{
    if (type == TYPE_FLOAT) {
        a64_transfer(0xBD400000, 2, to, from);
        a64_code(0x1E22C000 | to << 5 | to); /* make it a double */
    } else {
        a64_transfer(0xFD400000, 3, to, from);
    }
}

void target_store_real(uint32_t from, enum type type, const struct operand *to)
{
    if (type == TYPE_FLOAT) {
        a64_code(0x1E624000 | from << 5 | SPARE); /* make it a float */
        a64_transfer(0xBD000000, 2, SPARE, to);
    } else {
        a64_transfer(0xFD000000, 3, from, to);
    }
}

void target_store_real_argument(uint32_t from, uint32_t offset)
{
    a64_add_number(A64_SCRATCH, A64_STACK, (int32_t)offset);
    a64_code(0xFD000000 | A64_SCRATCH << 5 | from);
}

void target_operate_real(enum op op, uint32_t to)
{
    uint32_t code = 0x1E602800; /* add */

    if (op == OP_SUBTRACT) {
        code = 0x1E603800;
    } else if (op == OP_MULTIPLY) {
        code = 0x1E600800;
    } else if (op == OP_DIVIDE) {
        code = 0x1E601800;
    } else if (op != OP_ADD) {
        native_fail("real numbers can't be used like that");
    }
    a64_code(code | (to + 1) << 16 | to << 5 | to);
}

void target_negate_real(uint32_t to)
{
    a64_code(0x1E614000 | to << 5 | to);
}

void target_to_real(uint32_t to, uint32_t from)
{
    a64_code(0x1E620000 | (uint32_t)a64_registers[from] << 5 | to);
}

void target_to_word(uint32_t to, uint32_t from)
{
    a64_code(0x1E780000 | from << 5 | a64_registers[to]); /* towards 0 */
}

void target_compare_real(uint32_t first)
{
    a64_code(0x1E602000 | (first + 1) << 16 | first << 5);
}
