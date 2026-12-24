/* Format 11: floating point arithmetic. */
#include "cpu_float.h"

/* The operations. The other numbers are undefined, and two of those are traps of the unit. */
enum {
    FLOAT_ADD = 0,
    FLOAT_MOVE = 1,
    FLOAT_COMPARE = 2,
    FLOAT_SUBTRACT = 4,
    FLOAT_NEGATE = 5,
    FLOAT_DIVIDE = 8,
    FLOAT_MULTIPLY = 12,
    FLOAT_ABSOLUTE = 13,
};

/* MOV: any pattern of bits can be moved. */
static void move(struct cpu *cpu, struct cpu_pair pair, bool is_double)
{
    struct cpu_operand to;
    const struct cpu_raw value = cpu_float_source(cpu, pair.first, is_double);

    cpu_find_float(cpu, &to, pair.second, USE_WRITE, is_double);
    cpu_write_float(cpu, &to, is_double, value);
}

/* NEG and ABS: these change only the sign. */
static void change_sign(struct cpu *cpu, struct cpu_pair pair, bool is_double, bool absolute)
{
    const uint32_t sign = 1u << 31;
    struct cpu_operand to;
    struct cpu_number number;
    struct cpu_raw value = cpu_float_source(cpu, pair.first, is_double);

    cpu_find_float(cpu, &to, pair.second, USE_WRITE, is_double);
    if (!cpu_take_apart(&number, value, is_double)) {
        (void)cpu_float_error(cpu, FLOAT_INVALID);
        return;
    }
    uint32_t *top = is_double ? &value.high : &value.low;
    *top = absolute ? *top & ~sign : *top ^ sign;
    cpu_write_float(cpu, &to, is_double, value);
}

static void compare(struct cpu *cpu, struct cpu_pair pair, bool is_double)
{
    struct cpu_number first;
    struct cpu_number second;
    const struct cpu_raw first_raw = cpu_float_source(cpu, pair.first, is_double);
    const struct cpu_raw second_raw = cpu_float_source(cpu, pair.second, is_double);

    if (!cpu_take_apart(&first, first_raw, is_double) ||
        !cpu_take_apart(&second, second_raw, is_double)) {
        (void)cpu_float_error(cpu, FLOAT_INVALID);
        return;
    }
    const int32_t difference = cpu_float_compare(first, second);
    cpu_set_flag(cpu, CPU_ZERO, difference == 0);
    cpu_set_flag(cpu, CPU_NEGATIVE, difference > 0);
    cpu_set_flag(cpu, CPU_LOW, false);
}

/* Works out what the second operand becomes. Returns false if it can't be. */
static bool combine(struct cpu *cpu, uint32_t operation, struct cpu_number *value,
                    struct cpu_number source)
{
    const bool round_down = cpu_rounding_of(cpu) == ROUND_DOWN;

    switch (operation) {
    case FLOAT_ADD:
        *value = cpu_float_add(*value, source, round_down);
        return true;
    case FLOAT_SUBTRACT:
        source.negative = !source.negative;
        *value = cpu_float_add(*value, source, round_down);
        return true;
    case FLOAT_MULTIPLY:
        *value = cpu_float_multiply(*value, source);
        return true;
    default:
        if (source.bits == 0) {
            return cpu_float_error(cpu, value->bits == 0 ? FLOAT_INVALID : FLOAT_DIVIDE_BY_ZERO);
        }
        *value = cpu_float_divide(*value, source);
        return true;
    }
}

/* Changes the second operand, with the first. */
static void change(struct cpu *cpu, uint32_t operation, struct cpu_pair pair, bool is_double)
{
    struct cpu_operand to;
    struct cpu_number source;
    struct cpu_number value;
    const struct cpu_raw source_raw = cpu_float_source(cpu, pair.first, is_double);

    cpu_find_float(cpu, &to, pair.second, USE_CHANGE, is_double);
    struct cpu_raw raw = cpu_read_float(cpu, &to, is_double);
    if (!cpu_take_apart(&source, source_raw, is_double) ||
        !cpu_take_apart(&value, raw, is_double)) {
        (void)cpu_float_error(cpu, FLOAT_INVALID);
        return;
    }
    if (combine(cpu, operation, &value, source) && cpu_put_together(cpu, &raw, value, is_double)) {
        cpu_write_float(cpu, &to, is_double, raw);
    }
}

void cpu_format_11(struct cpu *cpu, uint32_t code)
{
    const bool is_double = (code & 1) == 0;
    const uint32_t operation = code >> 2 & 0xF;

    if ((code & 2) != 0) {
        cpu->trap = CPU_UNDEFINED;
        return;
    }
    const struct cpu_pair pair = cpu_two_operands(cpu, code >> 6);
    cpu_float_begin(cpu);
    switch (operation) {
    case FLOAT_ADD:
    case FLOAT_SUBTRACT:
    case FLOAT_MULTIPLY:
    case FLOAT_DIVIDE:
        change(cpu, operation, pair, is_double);
        break;
    case FLOAT_MOVE:
        move(cpu, pair, is_double);
        break;
    case FLOAT_COMPARE:
        compare(cpu, pair, is_double);
        break;
    case FLOAT_NEGATE:
    case FLOAT_ABSOLUTE:
        change_sign(cpu, pair, is_double, operation == FLOAT_ABSOLUTE);
        break;
    case 3:
    case 9:
        (void)cpu_float_error(cpu, FLOAT_ILLEGAL);
        break;
    default:
        cpu->trap = CPU_UNDEFINED;
    }
}
