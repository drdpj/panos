/* Making x86 code. Panos's address 0 is the processor's, so its addresses need no change. */
#include "x86_code.h"

/* The processor's numbers for our registers: the work ones, and then the kept ones. */
const uint8_t x86_registers[] = {EAX, ECX, EDX, EBX, ESI, EDI};

void x86_byte(uint32_t byte)
{
    object_add_code((uint8_t)byte);
}

void x86_word(int32_t word)
{
    object_add_code_word((uint32_t)word);
}

/* What an instruction works on: "part" is a register, or more of the instruction. */
void x86_operand(uint32_t part, const struct operand *operand)
{
    const uint32_t bits = part << 3;
    uint32_t base = EBP;

    switch (operand->kind) {
    case IN_REGISTER:
        x86_byte(0xC0 | bits | x86_registers[operand->reg]);
        return;
    case IN_MEMORY:
        x86_byte(0x05 | bits);
        object_add_change(SECTION_CODE, object_code_size(), operand->symbol, CHANGE_WORD);
        x86_word(operand->number);
        return;
    case AT_REGISTER:
        base = x86_registers[operand->reg];
        break;
    case IN_FRAME:
        break;
    case IS_NUMBER:
        native_fail("a number is used as a place");
        return;
    }
    if (operand->number == (int8_t)operand->number) {
        x86_byte(0x40 | bits | base);
        x86_byte((uint8_t)operand->number);
    } else {
        x86_byte(0x80 | bits | base);
        x86_word(operand->number);
    }
}

/* What is on the stack, at some distance from its top. */
void x86_stack_operand(uint32_t part, int32_t offset)
{
    x86_byte(0x84 | part << 3);
    x86_byte(0x24);
    x86_word(offset);
}

/* From one of the processor's registers to another. */
void x86_move(uint32_t to, uint32_t from)
{
    if (to != from) {
        x86_byte(0x89);
        x86_byte(0xC0 | from << 3 | to);
    }
}

void x86_push(const struct operand *operand)
{
    if (operand->kind == IS_NUMBER) {
        x86_byte(0x68);
        x86_word(operand->number);
    } else {
        x86_byte(0xFF);
        x86_operand(6, operand);
    }
}
