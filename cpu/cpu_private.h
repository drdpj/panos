/* What the files of the interpreter share. An instruction has a first part of one, two or three
   bytes, and then what its operands need: an index byte for each that has one, and then
   displacements or constants for the first operand, and then for the second. */
#ifndef CPU_PRIVATE_H
#define CPU_PRIVATE_H

#include "cpu.h"

/* ---- Lengths ---- */

/* How long an operand is, in bytes. */
enum cpu_size {
    CPU_BYTE = 1,
    CPU_WORD = 2,
    CPU_DOUBLE = 4,
};

/* Which bits are in a number of this length. */
static inline uint32_t cpu_mask(enum cpu_size size)
{
    return 0xFFFFFFFFu >> (32 - (8 * (uint32_t)size));
}

static inline uint32_t cpu_top_bit(enum cpu_size size)
{
    return 1u << ((8 * (uint32_t)size) - 1);
}

/* Fills the bits above a number with copies of its sign. */
static inline uint32_t cpu_extend(uint32_t value, enum cpu_size size)
{
    const uint32_t sign = cpu_top_bit(size);

    return ((value & cpu_mask(size)) ^ sign) - sign;
}

/* ---- Memory ---- */

static inline uint8_t *cpu_byte(const struct cpu *cpu, uint32_t address)
{
    return cpu->memory + (address & CPU_ADDRESS_BITS);
}

/* The compiler makes one instruction of this for x86. */
static inline uint32_t cpu_get_double(const struct cpu *cpu, uint32_t address)
{
    const uint8_t *from = cpu_byte(cpu, address);

    return (uint32_t)from[0] | (uint32_t)from[1] << 8 | (uint32_t)from[2] << 16 |
           (uint32_t)from[3] << 24;
}

static inline uint32_t cpu_get_word(const struct cpu *cpu, uint32_t address)
{
    const uint8_t *from = cpu_byte(cpu, address);

    return (uint32_t)from[0] | (uint32_t)from[1] << 8;
}

uint32_t cpu_get(const struct cpu *cpu, uint32_t address, enum cpu_size size);
void cpu_put(struct cpu *cpu, uint32_t address, enum cpu_size size, uint32_t value);

/* ---- Flags ---- */

static inline void cpu_set_flag(struct cpu *cpu, uint32_t flag, bool value)
{
    cpu->psr = value ? cpu->psr | flag : cpu->psr & ~flag;
}

/* ---- Operands (cpu_operand.c) ---- */

enum cpu_place {
    PLACE_REGISTER,
    PLACE_MEMORY,
    PLACE_CONSTANT,
};

struct cpu_operand {
    enum cpu_place place;
    uint32_t number;      /* of the register */
    uint32_t address;     /* in memory */
    uint32_t constant[2]; /* the second is the low half of a double precision number */
};

/* An operand as the instruction has it. */
struct cpu_general {
    uint8_t mode;
    uint8_t index; /* the index byte, if the mode has one */
};

/* What an instruction does with an operand. That decides what a register means, and whether the
   top of the stack is pushed or popped. */
enum cpu_use {
    USE_READ,
    USE_WRITE,
    USE_CHANGE,  /* it is read and then written */
    USE_ADDRESS, /* only its address matters. A register holds the address */
    USE_BITS,    /* the same, but bits can be in a register too */
};

/* The two operands of an instruction, the first and the second in the source text. */
struct cpu_pair {
    struct cpu_general first;
    struct cpu_general second;
};

/* Reads the index bytes. "modes" is the upper 10 bits of the first part: the first operand's mode
   is in the highest 5. cpu_one_operand is for an instruction with only that one. */
struct cpu_pair cpu_two_operands(struct cpu *cpu, uint32_t modes);
struct cpu_general cpu_one_operand(struct cpu *cpu, uint32_t mode);

/* Works out where an operand is. The first must be done before the second. "size" is in bytes. */
void cpu_find(struct cpu *cpu, struct cpu_operand *operand, struct cpu_general general,
              enum cpu_use use, uint32_t size);
uint32_t cpu_find_address(struct cpu *cpu, struct cpu_general general);

uint32_t cpu_read(const struct cpu *cpu, const struct cpu_operand *operand, enum cpu_size size);
void cpu_write(struct cpu *cpu, const struct cpu_operand *operand, enum cpu_size size,
               uint32_t value);

/* Finds an operand that is only read, and reads it. */
uint32_t cpu_source(struct cpu *cpu, struct cpu_general general, enum cpu_size size);
/* Finds an operand that is only written, and writes it. */
void cpu_result(struct cpu *cpu, struct cpu_general general, enum cpu_size size, uint32_t value);

/* The parts that come after the operands. */
uint32_t cpu_next_byte(struct cpu *cpu);
uint32_t cpu_next_displacement(struct cpu *cpu);

/* ---- Instructions ---- */

/* Each obeys an instruction of the formats in its name, as National numbers them. "code" is the
   whole of the first part, and cpu->next is after that. If it traps, that is in cpu->trap. */
void cpu_format_0(struct cpu *cpu, uint32_t code);  /* branches (cpu_control.c) */
void cpu_format_1(struct cpu *cpu, uint32_t code);  /* calls, and the stack (cpu_control.c) */
void cpu_format_2(struct cpu *cpu, uint32_t code);  /* quick constants (cpu_quick.c) */
void cpu_format_3(struct cpu *cpu, uint32_t code);  /* one operand (cpu_quick.c) */
void cpu_format_4(struct cpu *cpu, uint32_t code);  /* most arithmetic (cpu_arithmetic.c) */
void cpu_format_5(struct cpu *cpu, uint32_t code);  /* strings (cpu_string.c) */
void cpu_format_6(struct cpu *cpu, uint32_t code);  /* shifts, and single bits (cpu_shift.c) */
void cpu_format_7(struct cpu *cpu, uint32_t code);  /* blocks, multiplying (cpu_multiply.c) */
void cpu_format_8(struct cpu *cpu, uint32_t code);  /* fields and arrays (cpu_field.c) */
void cpu_format_9(struct cpu *cpu, uint32_t code);  /* conversions (cpu_convert.c) */
void cpu_format_11(struct cpu *cpu, uint32_t code); /* floating point (cpu_float.c) */

/* The length in the lowest two bits of a code. 2 isn't a length, but is taken as a double. */
static inline enum cpu_size cpu_size_of(uint32_t code)
{
    return (code & 3) < 2 ? (enum cpu_size)((code & 3) + 1) : CPU_DOUBLE;
}

/* cpu_control.c */
bool cpu_condition(const struct cpu *cpu, uint32_t condition);

/* cpu_arithmetic.c: these set the flags. */
uint32_t cpu_add(struct cpu *cpu, uint32_t a, uint32_t b, uint32_t carry, enum cpu_size size);
uint32_t cpu_subtract(struct cpu *cpu, uint32_t a, uint32_t b, uint32_t borrow, enum cpu_size size);
void cpu_compare(struct cpu *cpu, uint32_t first, uint32_t second, enum cpu_size size);

/* cpu_bits.c */
enum cpu_bit_action {
    BIT_KEEP,
    BIT_CLEAR,
    BIT_SET,
    BIT_INVERT,
};

void cpu_change_bit(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size,
                    enum cpu_bit_action action);
/* A field of up to 32 bits. "offset" counts from the lowest bit of the operand. */
uint32_t cpu_get_field(struct cpu *cpu, const struct cpu_operand *base, uint32_t offset,
                       uint32_t length);
void cpu_put_field(struct cpu *cpu, const struct cpu_operand *base, uint32_t offset,
                   uint32_t length, uint32_t value);

/* cpu_decimal.c */
uint32_t cpu_add_decimal(struct cpu *cpu, uint32_t a, uint32_t b, enum cpu_size size);
uint32_t cpu_subtract_decimal(struct cpu *cpu, uint32_t a, uint32_t b, enum cpu_size size);

/* cpu_divide.c */
void cpu_divide(struct cpu *cpu, uint32_t code);
void cpu_divide_long(struct cpu *cpu, struct cpu_pair pair, enum cpu_size size);

/* A pair of numbers of the same length, one after the other in memory. In registers they are in
   two, and the other of R0 is R1, and of R1 is R0. (cpu_multiply.c) */
struct cpu_long {
    uint32_t low;
    uint32_t high;
};
struct cpu_long cpu_read_long(const struct cpu *cpu, const struct cpu_operand *operand,
                              enum cpu_size size);
void cpu_write_long(struct cpu *cpu, const struct cpu_operand *operand, enum cpu_size size,
                    struct cpu_long value);

#endif
