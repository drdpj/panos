/* Makes the states that the interpreter's tests begin from. cpu_cases.py has the same, and explains
   them. The order in which random numbers are taken matters. */
#include "cpu_state.h"

/* Where things are in the window. */
enum {
    POINTERS = 0x1C0, /* addresses, for operands that are reached through memory */
    MODULE = 0x280,
    LINKS = 0x2A0,
    TABLE = 0x300,
    WORD_COUNT = CASE_WINDOW_SIZE / 4,
};

/* What is needed while a state is made. */
struct maker {
    enum case_kind kind;
    uint32_t random;
    bool half; /* the next word is the upper half of a double */
    uint32_t words[WORD_COUNT];
};

/* ---- Random numbers ---- */

static uint32_t next(struct maker *maker)
{
    uint32_t x = maker->random;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    maker->random = x;
    return x;
}

static uint32_t below(struct maker *maker, uint32_t limit)
{
    return (next(maker) >> 8) % limit;
}

/* An address near the middle of the window. */
static uint32_t pointer(struct maker *maker)
{
    const uint32_t address = CASE_WINDOW + 0xC0 + below(maker, 64);
    const bool aligned = maker->kind == CASE_SINGLES || maker->kind == CASE_DOUBLES;

    return aligned ? address & ~7u : address;
}

static uint32_t integer(struct maker *maker)
{
    static const uint32_t interesting[16] = {
        0,      1,      0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, 0x7F, 0x80,       0xFF,
        0x7FFF, 0x8000, 0xFFFF,     0x12345678, 0x99999999, 100,  0xFFFFFF9C, 0x80808080,
    };

    switch (below(maker, 4)) {
    case 0:
        return below(maker, 17) - 8;
    case 1:
        return interesting[below(maker, 16)];
    default:
        return next(maker);
    }
}

/* The highest 32 bits of a floating point number. Most are near 1. A few are 0, or patterns that
   aren't numbers, or very large or small. */
static uint32_t float_top(struct maker *maker, uint32_t fraction_bits, uint32_t bias)
{
    const uint32_t choice = below(maker, 32);
    const uint32_t sign = below(maker, 2) << 31;
    const uint32_t all = (1u << fraction_bits) - 1;
    uint32_t fraction = next(maker) & all;

    if (below(maker, 3) == 0) {
        fraction &= all + 1 - (1u << (fraction_bits - 3));
    }
    if (choice == 0) {
        return sign;
    }
    if (choice == 1) {
        return sign | fraction;
    }
    if (choice == 2) {
        return sign | ((2 * bias) + 1) << fraction_bits | (below(maker, 2) != 0 ? fraction : 0);
    }
    if (choice < 6) {
        return sign | (1 + below(maker, 2 * bias)) << fraction_bits | fraction;
    }
    if (choice < 12) {
        return sign | (bias + below(maker, 34)) << fraction_bits | fraction;
    }
    return sign | (bias + below(maker, 6) - 2) << fraction_bits | fraction;
}

static uint32_t word(struct maker *maker)
{
    if (maker->kind == CASE_SINGLES) {
        return float_top(maker, 23, 127);
    }
    if (maker->kind != CASE_DOUBLES) {
        return integer(maker);
    }
    maker->half = !maker->half;
    if (maker->half) {
        return below(maker, 2) != 0 ? next(maker) : 0;
    }
    return float_top(maker, 20, 1023);
}

/* ---- Memory ---- */

static uint32_t data_address(struct maker *maker)
{
    return CASE_WINDOW + 0x40 + (below(maker, 32) * 8);
}

static void make_memory(struct maker *maker)
{
    for (uint32_t i = 0; i < WORD_COUNT; i++) {
        maker->words[i] = word(maker);
    }
    for (uint32_t i = 0; i < 16; i++) {
        maker->words[(POINTERS / 4) + i] = data_address(maker);
    }
    maker->words[MODULE / 4] = CASE_WINDOW + 0x100;
    maker->words[(MODULE / 4) + 1] = CASE_WINDOW + LINKS;
    maker->words[(MODULE / 4) + 2] = CASE_WINDOW + CASE_CODE;
    for (uint32_t i = 0; i < 8; i++) {
        const uint32_t address = data_address(maker);

        maker->words[(LINKS / 4) + i] =
            i < 4 ? address : (CASE_WINDOW + MODULE) | below(maker, 0x10000) << 16;
    }
}

/* ---- Registers ---- */

static void make_registers(struct maker *maker, struct cpu *cpu)
{
    for (uint32_t i = 0; i < 5; i++) {
        cpu->r[i] = integer(maker);
    }
    cpu->r[5] = below(maker, 8) - 4;
    cpu->r[6] = pointer(maker);
    cpu->r[7] = pointer(maker);
    cpu->sp = pointer(maker);
    cpu->fp = pointer(maker);
    cpu->sb = pointer(maker);
    for (uint32_t i = 0; i < 8; i++) {
        cpu->f[i] = word(maker);
    }
    cpu->psr = CPU_USER | CPU_USER_STACK | (next(maker) & 0xE5);
    cpu->fsr = 0;
    if (below(maker, 4) == 0) {
        cpu->fsr = below(maker, 4) << 7;
    }
    cpu->module = CASE_WINDOW + MODULE;
    cpu->pc = CASE_WINDOW + CASE_CODE;
}

/* Half of the time the two strings begin the same. */
static void prepare_strings(struct maker *maker, struct cpu *cpu)
{
    cpu->r[0] = below(maker, 12);
    cpu->r[1] = pointer(maker) & ~3u;
    cpu->r[2] = pointer(maker) & ~3u;
    cpu->r[3] = CASE_WINDOW + TABLE;
    cpu->r[4] = maker->words[(0x100 / 4) + below(maker, 16)];
    if (below(maker, 2) == 0) {
        return;
    }
    const uint32_t from = (cpu->r[1] - CASE_WINDOW) / 4;
    const uint32_t to = (cpu->r[2] - CASE_WINDOW) / 4;
    const uint32_t count = 1 + below(maker, 8);
    for (uint32_t i = 0; i < count; i++) {
        maker->words[to + i] = maker->words[from + i];
    }
}

void cpu_state_make(struct cpu *cpu, uint8_t *window, uint32_t number, const struct cpu_case *test)
{
    static struct maker maker;

    maker.kind = (enum case_kind)test->kind;
    maker.random = (number * 0x9E3779B1u) + 0x1234567u;
    maker.half = false;
    cpu->memory = window - CASE_WINDOW;
    make_memory(&maker);
    make_registers(&maker, cpu);
    if (maker.kind == CASE_STRINGS) {
        prepare_strings(&maker, cpu);
    }
    if (maker.kind == CASE_RETURNS) {
        cpu->sp &= ~3u;
        maker.words[((cpu->sp - CASE_WINDOW) / 4) + 1] = CASE_WINDOW + MODULE;
    }
    for (uint32_t i = 0; i < CASE_WINDOW_SIZE; i++) {
        window[i] = (uint8_t)(maker.words[i / 4] >> (8 * (i % 4)));
    }
    for (uint32_t i = 0; i < test->length; i++) {
        window[CASE_CODE + i] = test->code[i];
    }
}

/* The real floating point unit sometimes says that ROUND, TRUNC and FLOOR rounded a number when
   they didn't, or the opposite. The interpreter doesn't copy that, so it isn't compared. */
void cpu_state_obey(struct cpu *cpu, const uint8_t *window)
{
    const uint32_t rounding_bits = 0x47;
    const bool is_format_9 = window[CASE_CODE] == 0x3E;
    const bool to_integer = (window[CASE_CODE + 1] & 0x20) != 0;

    (void)cpu_run(cpu, 1);
    if (is_format_9 && to_integer) {
        cpu->fsr &= ~rounding_bits;
    }
}

/* ---- What it is afterwards ---- */

void cpu_state_registers(const struct cpu *cpu, uint32_t *registers)
{
    registers[0] = (uint32_t)cpu->trap;
    registers[1] = cpu->pc;
    registers[2] = cpu->sp & CPU_ADDRESS_BITS;
    registers[3] = cpu->fp & CPU_ADDRESS_BITS;
    registers[4] = cpu->sb;
    registers[5] = cpu->module;
    registers[6] = cpu->psr & 0xFF;
    registers[7] = cpu->fsr;
    for (uint32_t i = 0; i < 8; i++) {
        registers[8 + i] = cpu->r[i];
        registers[16 + i] = cpu->f[i];
    }
}

static uint32_t add_byte(uint32_t sum, uint32_t byte)
{
    return (sum ^ (byte & 0xFF)) * 0x01000193u;
}

uint32_t cpu_state_sum(const struct cpu *cpu, const uint8_t *window)
{
    uint32_t registers[CASE_REGISTER_COUNT];
    uint32_t sum = 0x811C9DC5u;

    cpu_state_registers(cpu, registers);
    for (uint32_t i = 0; i < 4 * CASE_REGISTER_COUNT; i++) {
        sum = add_byte(sum, registers[i / 4] >> (8 * (i % 4)));
    }
    for (uint32_t i = 0; i < CASE_WINDOW_SIZE; i++) {
        sum = add_byte(sum, window[i]);
    }
    return sum;
}
