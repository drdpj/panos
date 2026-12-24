/* What the arm_*.c files share.

   The processor's registers: R0 to R3 are the work ones, and R4 to R9 are kept. R10 has where
   Panos's address 0 is, which every address needs. R11 has the frame's address. R12 and R14 are for
   use within one operation here. Real numbers are in D0 to D7, and D15 is for changing a word to a
   real number and back. */
#ifndef ARM_CODE_H
#define ARM_CODE_H

#include "target.h"

enum {
    ARM_BASE = 10,
    ARM_FRAME = 11,
    ARM_SCRATCH = 12,
    ARM_STACK = 13,
    ARM_LINK = 14,
    ARM_PC = 15,
};

/* An instruction that is always obeyed. */
static const uint32_t ARM_ALWAYS = 0xE0000000u;

void arm_code(uint32_t instruction);
/* Gets a number into a register, in the shortest way. */
void arm_number(uint32_t to, int32_t number);
/* Gets an address in Panos into a register. */
void arm_symbol(uint32_t to, uint32_t symbol, int32_t more);
/* Adds a number to a register. */
void arm_add_number(uint32_t to, uint32_t from, int32_t number);
/* Whether a number can be in an instruction, and the bits for that. */
bool arm_can_encode(uint32_t number, uint32_t *bits);
/* Finds a register and a distance for something in memory. The distance is less than "limit". */
uint32_t arm_place(const struct operand *operand, int32_t limit, int32_t *offset);
/* Gets an operand into a register: its own, or the scratch one. */
uint32_t arm_register(const struct operand *operand);
/* Numbers wait to be put after the code that uses them. This puts them now. */
void arm_put_numbers(bool jump_over);

#endif
