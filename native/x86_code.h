/* What the x86_*.c files share. */
#ifndef X86_CODE_H
#define X86_CODE_H

#include "target.h"

enum {
    EAX = 0,
    ECX = 1,
    EDX = 2,
    EBX = 3,
    ESP = 4,
    EBP = 5,
    ESI = 6,
    EDI = 7,
};

extern const uint8_t x86_registers[];

void x86_byte(uint32_t byte);
void x86_word(int32_t word);
void x86_operand(uint32_t part, const struct operand *operand);
void x86_stack_operand(uint32_t part, int32_t offset);
void x86_move(uint32_t to, uint32_t from);
void x86_push(const struct operand *operand);

#endif
