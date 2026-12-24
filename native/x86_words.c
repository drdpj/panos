/* x86: moving words, and arithmetic. */
#include "x86_code.h"

const enum machine target_machine = MACHINE_X86;
const uint32_t target_kept_registers = 3;
const uint32_t target_work_registers = 3;

/* ---- Moving ---- */

void target_load(uint32_t to, enum type type, const struct operand *from)
{
    const uint32_t reg = x86_registers[to];

    if (from->kind == IS_NUMBER) {
        if (from->number == 0) {
            x86_byte(0x31); /* an XOR with itself is shorter */
            x86_byte(0xC0 | reg << 3 | reg);
        } else {
            x86_byte(0xB8 | reg);
            x86_word(from->number);
        }
        return;
    }
    if (from->kind == IN_REGISTER) {
        x86_move(reg, x86_registers[from->reg]);
        return;
    }
    if (type == TYPE_BYTE || type == TYPE_SHORT) {
        x86_byte(0x0F);
        x86_byte(type == TYPE_BYTE ? 0xB6 : 0xBF);
    } else {
        x86_byte(0x8B);
    }
    x86_operand(reg, from);
}

static void begin_store(uint32_t code, enum type type)
{
    if (type == TYPE_SHORT) {
        x86_byte(0x66);
    }
    x86_byte(type == TYPE_BYTE ? code : code | 1);
}

void target_store(uint32_t from, enum type type, const struct operand *to)
{
    if (to->kind == IN_REGISTER) {
        x86_move(x86_registers[to->reg], x86_registers[from]);
        return;
    }
    begin_store(0x88, type);
    x86_operand(x86_registers[from], to);
}

void target_store_number(int32_t number, enum type type, const struct operand *to)
{
    if (to->kind == IN_REGISTER) {
        const struct operand from = {.kind = IS_NUMBER, .number = number};

        target_load(to->reg, TYPE_WORD, &from);
        return;
    }
    begin_store(0xC6, type);
    x86_operand(0, to);
    if (type == TYPE_BYTE) {
        x86_byte((uint8_t)number);
    } else if (type == TYPE_SHORT) {
        x86_byte((uint8_t)number);
        x86_byte((uint8_t)(number >> 8));
    } else {
        x86_word(number);
    }
}

void target_address(uint32_t to, const struct operand *of)
{
    x86_byte(0x8D);
    x86_operand(x86_registers[to], of);
}

/* ---- Arithmetic ---- */

/* The number of an operation that x86 has in a group of eight, or -1. */
static int32_t group_number(enum op op)
{
    switch (op) {
    case OP_ADD:
        return 0;
    case OP_OR:
        return 1;
    case OP_AND:
        return 4;
    case OP_SUBTRACT:
        return 5;
    case OP_XOR:
        return 6;
    default:
        return -1;
    }
}

static void operate(uint32_t group, uint32_t to, const struct operand *with)
{
    const struct operand self = {.kind = IN_REGISTER, .reg = to};

    if (with->kind != IS_NUMBER) {
        x86_byte(group << 3 | 0x03);
        x86_operand(x86_registers[to], with);
    } else if (with->number == (int8_t)with->number) {
        x86_byte(0x83);
        x86_operand(group, &self);
        x86_byte((uint8_t)with->number);
    } else {
        x86_byte(0x81);
        x86_operand(group, &self);
        x86_word(with->number);
    }
}

static void multiply(uint32_t to, const struct operand *with)
{
    const struct operand self = {.kind = IN_REGISTER, .reg = to};

    if (with->kind == IS_NUMBER) {
        x86_byte(0x69);
        x86_operand(x86_registers[to], &self);
        x86_word(with->number);
    } else {
        x86_byte(0x0F);
        x86_byte(0xAF);
        x86_operand(x86_registers[to], with);
    }
}

/* The processor only divides EDX and EAX. The one that has the other side is on the stack. */
static void divide(enum op op, uint32_t to, const struct operand *with)
{
    const bool has_signs = op == OP_DIVIDE || op == OP_REMAINDER;
    const uint32_t reg = x86_registers[to];
    const int32_t offset = reg == EAX ? 0 : 4;

    x86_push(with);
    if (reg != EAX) {
        x86_byte(0x50); /* push EAX */
        x86_move(EAX, reg);
    }
    if (has_signs) {
        x86_byte(0x99); /* EDX is the sign of EAX */
    } else {
        x86_byte(0x31);
        x86_byte(0xD2); /* EDX is 0 */
    }
    x86_byte(0xF7);
    x86_stack_operand(has_signs ? 7 : 6, offset);
    x86_move(reg, op == OP_DIVIDE || op == OP_DIVIDE_UNSIGNED ? EAX : EDX);
    if (reg != EAX) {
        x86_byte(0x58); /* pop EAX */
    }
    x86_byte(0x83);
    x86_byte(0xC4); /* drop a word */
    x86_byte(4);
}

/* How far to shift must be in CL, unless it is a number. */
static void shift(enum op op, uint32_t to, const struct operand *with)
{
    const struct operand count = {.kind = IN_REGISTER, .reg = 1};
    struct operand self = {.kind = IN_REGISTER, .reg = to};
    const uint32_t part = op == OP_SHIFT_LEFT ? 4 : 5;

    if (with->kind == IS_NUMBER) {
        x86_byte(0xC1);
        x86_operand(part, &self);
        x86_byte((uint8_t)with->number & 31);
        return;
    }
    if (to == 0) {
        target_load(1, TYPE_WORD, with);
    } else if (to == 1) {
        x86_push(with);
        x86_move(EDX, ECX);
        x86_byte(0x59); /* pop ECX */
        self.reg = 2;
    } else {
        x86_push(&count);
        target_load(1, TYPE_WORD, with);
    }
    x86_byte(0xD3);
    x86_operand(part, &self);
    if (to == 1) {
        x86_move(ECX, EDX);
    } else if (to == 2) {
        x86_byte(0x59);
    }
}

bool target_is_simple(enum op op, const struct operand *with)
{
    return group_number(op) >= 0 || op == OP_MULTIPLY ||
           ((op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT) && with->kind == IS_NUMBER);
}

void target_operate(enum op op, uint32_t to, const struct operand *with)
{
    if (group_number(op) >= 0) {
        operate((uint32_t)group_number(op), to, with);
    } else if (op == OP_MULTIPLY) {
        multiply(to, with);
    } else if (op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT) {
        shift(op, to, with);
    } else {
        divide(op, to, with);
    }
}

void target_change(enum op op, uint32_t to)
{
    x86_byte(0xF7);
    x86_byte(0xC0 | (op == OP_NOT ? 2 : 3) << 3 | x86_registers[to]);
}

void target_compare(uint32_t a, const struct operand *with)
{
    operate(7, a, with);
}
