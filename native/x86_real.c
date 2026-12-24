/* x86: real numbers. The processor's registers for them are a stack, which suits this: each number
   goes on the top, and an operation takes the two that are there. */
#include "x86_code.h"

const uint32_t target_real_registers = 8;

void target_load_real(uint32_t to, enum type type, const struct operand *from)
{
    (void)to;
    x86_byte(type == TYPE_FLOAT ? 0xD9 : 0xDD);
    x86_operand(0, from);
}

void target_store_real(uint32_t from, enum type type, const struct operand *to)
{
    (void)from;
    x86_byte(type == TYPE_FLOAT ? 0xD9 : 0xDD);
    x86_operand(3, to);
}

void target_store_real_argument(uint32_t from, uint32_t offset)
{
    (void)from;
    x86_byte(0xDD);
    x86_stack_operand(3, (int32_t)offset);
}

void target_operate_real(enum op op, uint32_t to)
{
    (void)to;
    x86_byte(0xDE);
    switch (op) {
    case OP_ADD:
        x86_byte(0xC1);
        break;
    case OP_SUBTRACT:
        x86_byte(0xE9);
        break;
    case OP_MULTIPLY:
        x86_byte(0xC9);
        break;
    case OP_DIVIDE:
        x86_byte(0xF9);
        break;
    default:
        native_fail("real numbers can't be used like that");
        break;
    }
}

void target_negate_real(uint32_t to)
{
    (void)to;
    x86_byte(0xD9);
    x86_byte(0xE0);
}

void target_to_real(uint32_t to, uint32_t from)
{
    (void)to;
    x86_byte(0x50 | x86_registers[from]); /* push */
    x86_byte(0xDB);
    x86_stack_operand(0, 0);
    x86_byte(0x83);
    x86_byte(0xC4);
    x86_byte(4);
}

/* The processor would round it to the nearest. It rounds towards 0 if two bits are set in its
   control word, and that must be put back. */
void target_to_word(uint32_t to, uint32_t from)
{
    (void)from;
    x86_byte(0x83);
    x86_byte(0xEC);
    x86_byte(8);
    x86_byte(0xD9);
    x86_stack_operand(7, 0); /* store the control word twice */
    x86_byte(0xD9);
    x86_stack_operand(7, 2);
    x86_byte(0x80);
    x86_stack_operand(1, 3); /* set the bits in the second */
    x86_byte(0x0C);
    x86_byte(0xD9);
    x86_stack_operand(5, 2);
    x86_byte(0xDB);
    x86_stack_operand(3, 4); /* store the number */
    x86_byte(0xD9);
    x86_stack_operand(5, 0);
    x86_byte(0x8B);
    x86_stack_operand(x86_registers[to], 4);
    x86_byte(0x83);
    x86_byte(0xC4);
    x86_byte(8);
}

/* The second is on the top, so they change places first. */
void target_compare_real(uint32_t first)
{
    (void)first;
    x86_byte(0xD9);
    x86_byte(0xC9);
    x86_byte(0xDF);
    x86_byte(0xF1); /* compare, and take one off */
    x86_byte(0xDD);
    x86_byte(0xD8); /* take off the other */
}
