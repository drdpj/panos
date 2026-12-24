/* The states of the processor that the interpreter's tests begin from. */
#ifndef CPU_STATE_H
#define CPU_STATE_H

#include "../cpu/cpu.h"

enum {
    CASE_WINDOW = 0x6000, /* the memory that each instruction can use */
    CASE_WINDOW_SIZE = 0x400,
    CASE_CODE = 0x200, /* from the start of the window */
    CASE_LONGEST_CODE = 22,
};

/* What the numbers in a state are mostly like. */
enum case_kind {
    CASE_INTEGERS,
    CASE_SINGLES,
    CASE_DOUBLES,
    CASE_STRINGS, /* the registers are ready for a string instruction */
    CASE_RETURNS, /* the stack is ready for a return */
};

struct cpu_case {
    uint32_t sum; /* of everything afterwards */
    uint8_t kind;
    uint8_t length; /* of the code */
    uint8_t code[CASE_LONGEST_CODE];
};

/* Makes the registers and the window from the number of a case, and puts its code in the window.
   The instruction uses no other memory. */
void cpu_state_make(struct cpu *cpu, uint8_t *window, uint32_t number, const struct cpu_case *test);

/* Obeys the instruction. */
void cpu_state_obey(struct cpu *cpu, const uint8_t *window);

/* Adds up the registers and the window. */
uint32_t cpu_state_sum(const struct cpu *cpu, const uint8_t *window);

/* The registers, in the order that the sum has them. */
enum {
    CASE_REGISTER_COUNT = 24,
};

void cpu_state_registers(const struct cpu *cpu, uint32_t *registers);

#endif
