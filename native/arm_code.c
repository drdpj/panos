/* Making 32-bit ARM code. */
#include "arm_code.h"

/* A number that an instruction can't hold is put in the code, not far after it. */
enum {
    MOST_NUMBERS = 256,
    LONGEST_DISTANCE = 3000, /* it can be 4095, but one operation can add some code */
    NO_SYMBOL = -1,
};

static struct {
    uint32_t used_at; /* the instruction */
    int32_t number;
    int32_t symbol;
} numbers[MOST_NUMBERS];

static uint32_t number_count;

void arm_put_numbers(bool jump_over)
{
    if (number_count == 0) {
        return;
    }
    if (jump_over) {
        object_add_code_word(ARM_ALWAYS | 0x0A000000 | (number_count - 1));
    }
    for (uint32_t i = 0; i < number_count; i++) {
        const uint32_t at = object_code_size();
        const uint32_t distance = at - (numbers[i].used_at + 8);

        object_put_code(numbers[i].used_at, object_get_code(numbers[i].used_at) | distance);
        if (numbers[i].symbol != NO_SYMBOL) {
            object_add_change(SECTION_CODE, at, (uint32_t)numbers[i].symbol, CHANGE_WORD);
        }
        object_add_code_word((uint32_t)numbers[i].number);
    }
    number_count = 0;
}

void arm_code(uint32_t instruction)
{
    if (number_count != 0 && object_code_size() - numbers[0].used_at > LONGEST_DISTANCE) {
        arm_put_numbers(true);
    }
    object_add_code_word(instruction);
}

static void load_number(uint32_t to, int32_t number, int32_t symbol)
{
    if (number_count == MOST_NUMBERS) {
        arm_put_numbers(true);
    }
    arm_code(ARM_ALWAYS | 0x059F0000 | to << 12);
    numbers[number_count].used_at = object_code_size() - 4;
    numbers[number_count].number = number;
    numbers[number_count].symbol = symbol;
    number_count++;
}

/* An instruction has 8 bits of a number, and how far to turn them: an even number of places. */
bool arm_can_encode(uint32_t number, uint32_t *bits)
{
    for (uint32_t turn = 0; turn < 16; turn++) {
        const uint32_t turned =
            turn == 0 ? number : number << (2 * turn) | number >> (32 - (2 * turn));

        if (turned < 256) {
            *bits = turn << 8 | turned;
            return true;
        }
    }
    return false;
}

void arm_number(uint32_t to, int32_t number)
{
    uint32_t bits = 0;

    if (arm_can_encode((uint32_t)number, &bits)) {
        arm_code(ARM_ALWAYS | 0x03A00000 | to << 12 | bits);
    } else if (arm_can_encode(~(uint32_t)number, &bits)) {
        arm_code(ARM_ALWAYS | 0x03E00000 | to << 12 | bits);
    } else {
        load_number(to, number, NO_SYMBOL);
    }
}

void arm_symbol(uint32_t to, uint32_t symbol, int32_t more)
{
    load_number(to, more, (int32_t)symbol);
}

/* A number that doesn't fit is added in parts, so that this needs no other register. */
void arm_add_number(uint32_t to, uint32_t from, int32_t number)
{
    const uint32_t code = ARM_ALWAYS | (number < 0 ? 0x02400000u : 0x02800000u);
    uint32_t left = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    uint32_t bits = 0;

    if (left == 0 && to != from) {
        arm_code(ARM_ALWAYS | 0x01A00000 | to << 12 | from);
    }
    while (left != 0) {
        uint32_t part = left;

        if (!arm_can_encode(part, &bits)) {
            part = left & 0xFFu << ((uint32_t)__builtin_ctz(left) & ~1u);
            (void)arm_can_encode(part, &bits);
        }
        arm_code(code | from << 16 | to << 12 | bits);
        from = to;
        left -= part;
    }
}

uint32_t arm_place(const struct operand *operand, int32_t limit, int32_t *offset)
{
    uint32_t base = ARM_FRAME;

    *offset = operand->number;
    if (operand->kind == IN_MEMORY) {
        arm_symbol(ARM_SCRATCH, operand->symbol, operand->number);
        arm_code(ARM_ALWAYS | 0x00800000 | ARM_SCRATCH << 16 | ARM_SCRATCH << 12 | ARM_BASE);
        *offset = 0;
        return ARM_SCRATCH;
    }
    if (operand->kind == AT_REGISTER) {
        arm_code(ARM_ALWAYS | 0x00800000 | ARM_BASE << 16 | ARM_SCRATCH << 12 | operand->reg);
        base = ARM_SCRATCH;
    }
    if (*offset >= limit || *offset <= -limit) {
        arm_add_number(ARM_SCRATCH, base, *offset);
        base = ARM_SCRATCH;
        *offset = 0;
    }
    return base;
}

uint32_t arm_register(const struct operand *operand)
{
    if (operand->kind == IN_REGISTER) {
        return operand->reg;
    }
    if (operand->kind == IS_NUMBER) {
        arm_number(ARM_SCRATCH, operand->number);
    } else {
        int32_t offset = 0;
        const uint32_t base = arm_place(operand, 4096, &offset);
        const uint32_t up = offset >= 0 ? 0x00800000 : 0;

        arm_code(ARM_ALWAYS | 0x05100000 | up | base << 16 | ARM_SCRATCH << 12 |
                 (uint32_t)(offset >= 0 ? offset : -offset));
    }
    return ARM_SCRATCH;
}
