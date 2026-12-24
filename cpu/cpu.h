/* An interpreter for the NS32016, the processor that Panos's programs are written for, and its
   floating point unit, the NS32081. It knows nothing about Panos. None of it comes from Acorn.

   The rules come from the NS32000 Guide, https://github.com/rob-smallshire/ns32000-guide, and the
   tests compare it with the 32016 in Beebium.

   Programs always run in user mode, as Panos runs them. So there is only one stack pointer, and an
   instruction that needs supervisor mode is a trap. Interrupts aren't here: whatever runs a program
   can stop between instructions. */
#ifndef CPU_H
#define CPU_H

#include <stdbool.h>
#include <stdint.h>

/* The flags in the processor status register. */
enum {
    CPU_CARRY = 1u << 0,
    CPU_LOW = 1u << 2, /* the second operand of a comparison is less, without signs, */
    CPU_FLAG = 1u << 5,
    CPU_ZERO = 1u << 6,
    CPU_NEGATIVE = 1u << 7, /* or with them */
    CPU_USER = 1u << 8,
    CPU_USER_STACK = 1u << 9,
};

/* Why the processor stopped. These are the numbers of its traps, but for the first. */
enum cpu_trap {
    CPU_NO_TRAP = 0,
    CPU_FLOATING_POINT = 3,
    CPU_ILLEGAL = 4, /* it needs supervisor mode */
    CPU_SUPERVISOR_CALL = 5,
    CPU_DIVIDE_BY_ZERO = 6,
    CPU_FLAG_SET = 7, /* the instruction FLAG found it set */
    CPU_BREAKPOINT = 8,
    CPU_UNDEFINED = 10,
};

struct cpu {
    uint32_t r[8];
    uint32_t pc;
    uint32_t sp;
    uint32_t fp;
    uint32_t sb; /* where the variables of the current module are */
    uint32_t module;
    uint32_t psr;
    uint32_t f[8]; /* a double is in two of these, the low half in the even one */
    uint32_t fsr;

    uint8_t
        *memory; /* address 0. There must be 16 MB, or nothing that matters in what is missing */

    /* What is written to an address in the last 16 bytes goes to this too, if it isn't null. A
       machine can have registers there. */
    void (*write_register)(uint32_t number, uint32_t value);

    /* The rest is about the instruction that is being obeyed. */
    uint32_t next; /* the address after the parts of it that have been read */
    enum cpu_trap trap;
};

/* Obeys instructions until one of them traps, or there have been as many as the limit. After a
   trap, the registers are as they were before that instruction. (cpu.c) */
enum cpu_trap cpu_run(struct cpu *cpu, uint32_t limit);

/* What CXPD does: calls the procedure with this descriptor. cpu->next is where it returns to. */
void cpu_call(struct cpu *cpu, uint32_t descriptor);

/* Memory, as the processor sees it. Addresses have 24 bits, and any others are ignored. Programs
   may keep something in them. */
enum {
    CPU_ADDRESS_BITS = 0xFFFFFF,
    CPU_REGISTERS = 0xFFFFF0, /* where they are */
};

uint32_t cpu_load(const struct cpu *cpu, uint32_t address);
void cpu_store(struct cpu *cpu, uint32_t address, uint32_t value);

/* The stack, one double word at a time. */
void cpu_push(struct cpu *cpu, uint32_t value);
uint32_t cpu_pop(struct cpu *cpu);

#endif
