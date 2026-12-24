/* AArch64: moving words, and arithmetic. */
#include "a64_code.h"

const enum machine target_machine = MACHINE_A64;
const uint32_t target_kept_registers = 8;
const uint32_t target_work_registers = 8;

/* ---- Moving ---- */

static void move(uint32_t to, uint32_t from)
{
    if (to != from) {
        a64_code(0x2A0003E0 | from << 16 | to);
    }
}

/* The instruction that loads or stores a type, and how large it is as a power of 2. */
static uint32_t transfer_code(enum type type, bool is_load, uint32_t *scale)
{
    if (type == TYPE_BYTE) {
        *scale = 0;
        return is_load ? 0x39400000 : 0x39000000;
    }
    if (type == TYPE_SHORT) {
        *scale = 1;
        return is_load ? 0x79C00000 : 0x79000000; /* loads it with its sign */
    }
    *scale = 2;
    return is_load ? 0xB9400000 : 0xB9000000;
}

static void transfer(uint32_t reg, enum type type, const struct operand *place, bool is_load)
{
    uint32_t scale = 0;
    const uint32_t code = transfer_code(type, is_load, &scale);

    a64_transfer(code, scale, reg, place);
}

void target_load(uint32_t to, enum type type, const struct operand *from)
{
    const uint32_t reg = a64_registers[to];

    if (from->kind == IS_NUMBER) {
        a64_number(reg, from->number);
    } else if (from->kind == IN_REGISTER) {
        move(reg, a64_registers[from->reg]);
    } else {
        transfer(reg, type, from, true);
    }
}

void target_store(uint32_t from, enum type type, const struct operand *to)
{
    if (to->kind == IN_REGISTER) {
        move(a64_registers[to->reg], a64_registers[from]);
    } else {
        transfer(a64_registers[from], type, to, false);
    }
}

void target_store_number(int32_t number, enum type type, const struct operand *to)
{
    if (to->kind == IN_REGISTER) {
        a64_number(a64_registers[to->reg], number);
        return;
    }
    if (number != 0) {
        a64_number(A64_SECOND, number);
    }
    transfer(number != 0 ? A64_SECOND : A64_ZERO, type, to, false);
}

void target_address(uint32_t to, const struct operand *of)
{
    const uint32_t reg = a64_registers[to];

    if (of->kind == IN_MEMORY) {
        a64_symbol(reg, of->symbol, of->number);
        return;
    }
    a64_add_number(A64_SCRATCH, A64_FRAME, of->number);
    a64_code(0x4B000000 | A64_BASE << 16 | A64_SCRATCH << 5 | reg);
}

/* ---- Arithmetic ---- */

/* Adds or subtracts a number, or compares with one. Returns false if it doesn't fit. */
static bool with_number(uint32_t code, uint32_t to, uint32_t from, int32_t number)
{
    enum {
        SUBTRACT = 1 << 30,
    };

    const uint32_t size = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;

    if (size > 0xFFF) {
        return false;
    }
    a64_code((number < 0 ? code ^ SUBTRACT : code) | size << 10 | from << 5 | to);
    return true;
}

/* The instruction that does an operation with two registers. */
static uint32_t code_of(enum op op)
{
    switch (op) {
    case OP_ADD:
        return 0x0B000000;
    case OP_SUBTRACT:
        return 0x4B000000;
    case OP_AND:
        return 0x0A000000;
    case OP_OR:
        return 0x2A000000;
    case OP_XOR:
        return 0x4A000000;
    case OP_SHIFT_LEFT:
        return 0x1AC02000;
    case OP_SHIFT_RIGHT:
        return 0x1AC02400;
    case OP_MULTIPLY:
        return 0x1B007C00;
    case OP_DIVIDE:
    case OP_REMAINDER:
        return 0x1AC00C00;
    default:
        return 0x1AC00800; /* divide without signs */
    }
}

/* Some numbers of 1 bits, from the lowest, can be in an instruction. */
static bool and_with_ones(uint32_t reg, int32_t number)
{
    const uint32_t bits = (uint32_t)number;

    if (bits == 0 || bits == UINT32_MAX || (bits & (bits + 1)) != 0) {
        return false;
    }
    const uint32_t count = (uint32_t)__builtin_ctz(~bits);
    a64_code(0x12000000 | (count - 1) << 10 | reg << 5 | reg);
    return true;
}

static void shift_by_number(enum op op, uint32_t reg, uint32_t count)
{
    count &= 31;
    if (op == OP_SHIFT_LEFT) {
        a64_code(0x53000000 | ((32 - count) & 31) << 16 | (31 - count) << 10 | reg << 5 | reg);
    } else {
        a64_code(0x53007C00 | count << 16 | reg << 5 | reg);
    }
}

/* The processor makes 0 of a division by 0, but it should be an exception. */
static void check_divisor(uint32_t reg)
{
    a64_code(0x35000040 | reg); /* go past the next, if it isn't 0 */
    a64_code(0x00000006);       /* exceptions.c knows this as a division by 0 */
}

static void divide(enum op op, uint32_t reg, uint32_t with)
{
    const uint32_t code = code_of(op) | with << 16 | reg << 5;

    check_divisor(with);
    if (op == OP_DIVIDE || op == OP_DIVIDE_UNSIGNED) {
        a64_code(code | reg);
        return;
    }
    a64_code(code | A64_SECOND);
    a64_code(0x1B008000 | with << 16 | reg << 10 | A64_SECOND << 5 | reg); /* what is left */
}

bool target_is_simple(enum op op, const struct operand *with)
{
    (void)op;
    (void)with;
    return true; /* nothing here needs another work register */
}

void target_operate(enum op op, uint32_t to, const struct operand *with)
{
    const uint32_t reg = a64_registers[to];

    if (with->kind == IS_NUMBER) {
        if ((op == OP_ADD && with_number(0x11000000, reg, reg, with->number)) ||
            (op == OP_SUBTRACT && with_number(0x51000000, reg, reg, with->number)) ||
            (op == OP_AND && and_with_ones(reg, with->number))) {
            return;
        }
        if (op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT) {
            shift_by_number(op, reg, (uint32_t)with->number);
            return;
        }
    }
    const uint32_t second = a64_register(with);
    if (op == OP_DIVIDE || op == OP_REMAINDER || op == OP_DIVIDE_UNSIGNED ||
        op == OP_REMAINDER_UNSIGNED) {
        divide(op, reg, second);
    } else {
        a64_code(code_of(op) | second << 16 | reg << 5 | reg);
    }
}

void target_change(enum op op, uint32_t to)
{
    const uint32_t reg = a64_registers[to];

    a64_code((op == OP_NOT ? 0x2A2003E0 : 0x4B0003E0) | reg << 16 | reg);
}

void target_compare(uint32_t a, const struct operand *with)
{
    const uint32_t reg = a64_registers[a];

    if (with->kind == IS_NUMBER && with_number(0x71000000, A64_ZERO, reg, with->number)) {
        return;
    }
    a64_code(0x6B000000 | a64_register(with) << 16 | reg << 5 | A64_ZERO);
}
