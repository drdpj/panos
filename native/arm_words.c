/* 32-bit ARM: moving words, and arithmetic. */
#include "arm_code.h"

const enum machine target_machine = MACHINE_ARM;
const uint32_t target_kept_registers = 6;
const uint32_t target_work_registers = 4;

/* ---- Moving ---- */

static void move(uint32_t to, uint32_t from)
{
    if (to != from) {
        arm_code(ARM_ALWAYS | 0x01A00000 | to << 12 | from);
    }
}

/* Loads or stores. The instructions for 16 bits are different from the others. */
static void transfer(uint32_t reg, enum type type, const struct operand *place, bool is_load)
{
    enum {
        LOAD = 1 << 20,
        UP = 1 << 23,
        ONE_BYTE = 1 << 22,
    };

    int32_t offset = 0;
    const uint32_t base = arm_place(place, type == TYPE_SHORT ? 256 : 4096, &offset);
    const uint32_t distance = (uint32_t)(offset >= 0 ? offset : -offset);
    uint32_t code = base << 16 | reg << 12 | (offset >= 0 ? UP : 0) | (is_load ? LOAD : 0);

    if (type == TYPE_SHORT) {
        code |= 0x014000B0 | (distance >> 4) << 8 | (distance & 15);
        code |= is_load ? 0x40 : 0; /* with its sign */
    } else {
        code |= 0x05000000 | distance | (type == TYPE_BYTE ? ONE_BYTE : 0);
    }
    arm_code(ARM_ALWAYS | code);
}

void target_load(uint32_t to, enum type type, const struct operand *from)
{
    if (from->kind == IS_NUMBER) {
        arm_number(to, from->number);
    } else if (from->kind == IN_REGISTER) {
        move(to, from->reg);
    } else {
        transfer(to, type, from, true);
    }
}

void target_store(uint32_t from, enum type type, const struct operand *to)
{
    if (to->kind == IN_REGISTER) {
        move(to->reg, from);
    } else {
        transfer(from, type, to, false);
    }
}

void target_store_number(int32_t number, enum type type, const struct operand *to)
{
    if (to->kind == IN_REGISTER) {
        arm_number(to->reg, number);
    } else {
        arm_number(ARM_LINK, number);
        transfer(ARM_LINK, type, to, false);
    }
}

void target_address(uint32_t to, const struct operand *of)
{
    if (of->kind == IN_MEMORY) {
        arm_symbol(to, of->symbol, of->number);
        return;
    }
    arm_code(ARM_ALWAYS | 0x00400000 | ARM_FRAME << 16 | to << 12 | ARM_BASE);
    arm_add_number(to, to, of->number);
}

/* ---- Arithmetic ---- */

/* The bits of an instruction that does an operation, or 0. */
static uint32_t bits_of(enum op op)
{
    switch (op) {
    case OP_ADD:
        return 0x00800000;
    case OP_SUBTRACT:
        return 0x00400000;
    case OP_OR:
        return 0x01800000;
    case OP_XOR:
        return 0x00200000;
    default:
        return 0;
    }
}

static void operate(uint32_t code, uint32_t to, const struct operand *with)
{
    uint32_t bits = 0;

    if (with->kind == IS_NUMBER && arm_can_encode((uint32_t)with->number, &bits)) {
        arm_code(ARM_ALWAYS | 0x02000000 | code | to << 16 | to << 12 | bits);
    } else {
        const uint32_t reg = arm_register(with);

        arm_code(ARM_ALWAYS | code | to << 16 | to << 12 | reg);
    }
}

static void shift(enum op op, uint32_t to, const struct operand *with)
{
    const uint32_t direction = op == OP_SHIFT_LEFT ? 0 : 0x20;

    if (with->kind == IS_NUMBER) {
        if ((with->number & 31) != 0) {
            arm_code(ARM_ALWAYS | 0x01A00000 | to << 12 | ((uint32_t)with->number & 31) << 7 |
                     direction | to);
        }
        return;
    }
    const uint32_t reg = arm_register(with);
    arm_code(ARM_ALWAYS | 0x01A00010 | to << 12 | reg << 8 | direction | to);
}

/* The two numbers are put on the stack, and what comes back there is the quotient and what is left.
   Only the scratch registers are changed. */
static void divide(enum op op, uint32_t to, const struct operand *with)
{
    static const uint8_t with_signs[] = "native divide";
    static const uint8_t without[] = "native divide unsigned";
    const bool has_signs = op == OP_DIVIDE || op == OP_REMAINDER;
    const bool wants_quotient = op == OP_DIVIDE || op == OP_DIVIDE_UNSIGNED;
    const uint32_t symbol = has_signs ? object_symbol(with_signs, sizeof with_signs - 1)
                                      : object_symbol(without, sizeof without - 1);
    const uint32_t reg = arm_register(with);
    const uint32_t push = ARM_ALWAYS | 0x052D0004;
    const uint32_t pop = ARM_ALWAYS | 0x049D0004;

    arm_code(push | reg << 12);
    arm_code(push | to << 12);
    target_call(symbol);
    arm_code(pop | (wants_quotient ? to : ARM_SCRATCH) << 12);
    arm_code(pop | (wants_quotient ? ARM_SCRATCH : to) << 12);
}

bool target_is_simple(enum op op, const struct operand *with)
{
    (void)op;
    (void)with;
    return true; /* nothing here needs another work register */
}

void target_operate(enum op op, uint32_t to, const struct operand *with)
{
    uint32_t bits = 0;

    if (op == OP_AND) {
        if (with->kind == IS_NUMBER && arm_can_encode(~(uint32_t)with->number, &bits)) {
            arm_code(ARM_ALWAYS | 0x03C00000 | to << 16 | to << 12 | bits); /* clear the others */
        } else if (with->kind == IS_NUMBER && with->number == 0xFFFF) {
            arm_code(ARM_ALWAYS | 0x06FF0070 | to << 12 | to);
        } else {
            operate(0, to, with);
        }
    } else if (op == OP_ADD && with->kind == IS_NUMBER) {
        arm_add_number(to, to, with->number);
    } else if (bits_of(op) != 0) {
        operate(bits_of(op), to, with);
    } else if (op == OP_MULTIPLY) {
        const uint32_t reg = arm_register(with);

        arm_code(ARM_ALWAYS | 0x00000090 | to << 16 | to << 8 | reg);
    } else if (op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT) {
        shift(op, to, with);
    } else {
        divide(op, to, with);
    }
}

void target_change(enum op op, uint32_t to)
{
    if (op == OP_NOT) {
        arm_code(ARM_ALWAYS | 0x01E00000 | to << 12 | to);
    } else {
        arm_code(ARM_ALWAYS | 0x02600000 | to << 16 | to << 12);
    }
}

void target_compare(uint32_t a, const struct operand *with)
{
    uint32_t bits = 0;

    if (with->kind == IS_NUMBER && arm_can_encode((uint32_t)with->number, &bits)) {
        arm_code(ARM_ALWAYS | 0x03500000 | a << 16 | bits);
    } else if (with->kind == IS_NUMBER && arm_can_encode(0u - (uint32_t)with->number, &bits) &&
               with->number != 0) {
        arm_code(ARM_ALWAYS | 0x03700000 | a << 16 | bits);
    } else {
        const uint32_t reg = arm_register(with);

        arm_code(ARM_ALWAYS | 0x01500000 | a << 16 | reg);
    }
}
