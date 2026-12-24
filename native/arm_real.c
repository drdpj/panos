/* 32-bit ARM: real numbers. */
#include "arm_code.h"

const uint32_t target_real_registers = 8;

/* Loads or stores one. The distance is in words. */
static void transfer(uint32_t reg, enum type type, const struct operand *place, bool is_load)
{
    enum {
        LOAD = 1 << 20,
        UP = 1 << 23,
        FLOAT_15_HIGH = 1 << 22, /* with 15 << 12, it is the second half of D15 */
    };

    int32_t offset = 0;
    const uint32_t base = arm_place(place, 1024, &offset);
    const uint32_t words = (uint32_t)(offset >= 0 ? offset : -offset) / 4;
    const uint32_t code = base << 16 | (offset >= 0 ? UP : 0) | (is_load ? LOAD : 0) | words;

    if (type == TYPE_FLOAT) {
        arm_code(ARM_ALWAYS | 0x0D000A00 | FLOAT_15_HIGH | 15 << 12 | code);
    } else {
        arm_code(ARM_ALWAYS | 0x0D000B00 | reg << 12 | code);
    }
}

void target_load_real(uint32_t to, enum type type, const struct operand *from)
{
    transfer(to, type, from, true);
    if (type == TYPE_FLOAT) {
        arm_code(ARM_ALWAYS | 0x0EB70AEF | to << 12); /* make it a double */
    }
}

void target_store_real(uint32_t from, enum type type, const struct operand *to)
{
    if (type == TYPE_FLOAT) {
        arm_code(ARM_ALWAYS | 0x0EF7FBC0 | from); /* make it a float */
    }
    transfer(from, type, to, false);
}

void target_store_real_argument(uint32_t from, uint32_t offset)
{
    if (offset < 1024) {
        arm_code(ARM_ALWAYS | 0x0D800B00 | ARM_STACK << 16 | from << 12 | (offset / 4));
    } else {
        arm_add_number(ARM_SCRATCH, ARM_STACK, (int32_t)offset);
        arm_code(ARM_ALWAYS | 0x0D800B00 | ARM_SCRATCH << 16 | from << 12);
    }
}

void target_operate_real(enum op op, uint32_t to)
{
    uint32_t code = 0x0E300B00; /* add */

    if (op == OP_SUBTRACT) {
        code = 0x0E300B40;
    } else if (op == OP_MULTIPLY) {
        code = 0x0E200B00;
    } else if (op == OP_DIVIDE) {
        code = 0x0E800B00;
    } else if (op != OP_ADD) {
        native_fail("real numbers can't be used like that");
    }
    arm_code(ARM_ALWAYS | code | to << 16 | to << 12 | (to + 1));
}

void target_negate_real(uint32_t to)
{
    arm_code(ARM_ALWAYS | 0x0EB10B40 | to << 12 | to);
}

void target_to_real(uint32_t to, uint32_t from)
{
    arm_code(ARM_ALWAYS | 0x0E0F0A90 | from << 12); /* to the second half of D15 */
    arm_code(ARM_ALWAYS | 0x0EB80BEF | to << 12);
}

void target_to_word(uint32_t to, uint32_t from)
{
    arm_code(ARM_ALWAYS | 0x0EFDFBC0 | from); /* towards 0 */
    arm_code(ARM_ALWAYS | 0x0E1F0A90 | to << 12);
}

void target_compare_real(uint32_t first)
{
    arm_code(ARM_ALWAYS | 0x0EB40B40 | first << 12 | (first + 1));
    arm_code(ARM_ALWAYS | 0x0EF1FA10); /* the result to the processor's own flags */
}
