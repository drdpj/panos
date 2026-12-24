/* What the a64_*.c files share.

   The processor's registers: W0 to W7 are the work ones, and W19 to W26 are kept. X28 has where
   Panos's address 0 is, which every address needs. X29 has the frame's address. X16 and X17 are for
   use within one operation here. Real numbers are in D0 to D7, and D16 is for changing a word to a
   real number and back. */
#ifndef A64_CODE_H
#define A64_CODE_H

#include "target.h"

enum {
    A64_SCRATCH = 16,
    A64_SECOND = 17,
    A64_BASE = 28,
    A64_FRAME = 29,
    A64_LINK = 30,
    A64_STACK = 31,
    A64_ZERO = 31, /* the same number, in other instructions */
};

extern const uint8_t a64_registers[]; /* the processor's numbers for ours */

void a64_code(uint32_t instruction);
void a64_number(uint32_t to, int32_t number);
/* Gets an address in Panos into a register. */
void a64_symbol(uint32_t to, uint32_t symbol, int32_t more);
/* Adds a number to a whole address, of 64 bits. */
void a64_add_number(uint32_t to, uint32_t from, int32_t number);
/* Loads or stores. "code" is the instruction whose distance is counted in things of its own size,
   which is 1 << "scale" bytes. */
void a64_transfer(uint32_t code, uint32_t scale, uint32_t reg, const struct operand *place);
/* Gets an operand into a register: its own, or the scratch one. */
uint32_t a64_register(const struct operand *operand);

#endif
