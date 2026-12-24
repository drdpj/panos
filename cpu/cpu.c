/* The interpreter's main loop, and the processor's memory. */
#include "cpu.h"
#include "cpu_private.h"

/* ---- Memory ---- */

uint32_t cpu_load(const struct cpu *cpu, uint32_t address)
{
    return cpu_get_double(cpu, address);
}

void cpu_store(struct cpu *cpu, uint32_t address, uint32_t value)
{
    cpu_put(cpu, address, CPU_DOUBLE, value);
}

/* Reads a number, with zeros above it. */
uint32_t cpu_get(const struct cpu *cpu, uint32_t address, enum cpu_size size)
{
    switch (size) {
    case CPU_BYTE:
        return *cpu_byte(cpu, address);
    case CPU_WORD:
        return cpu_get_word(cpu, address);
    default:
        return cpu_get_double(cpu, address);
    }
}

void cpu_put(struct cpu *cpu, uint32_t address, enum cpu_size size, uint32_t value)
{
    uint8_t *to = cpu_byte(cpu, address);

    if ((address & CPU_ADDRESS_BITS) >= CPU_REGISTERS && cpu->write_register) {
        cpu->write_register(address % 16, value);
        return;
    }
    to[0] = (uint8_t)value;
    if (size == CPU_BYTE) {
        return;
    }
    to[1] = (uint8_t)(value >> 8);
    if (size == CPU_WORD) {
        return;
    }
    to[2] = (uint8_t)(value >> 16);
    to[3] = (uint8_t)(value >> 24);
}

void cpu_push(struct cpu *cpu, uint32_t value)
{
    cpu->sp -= 4;
    cpu_put(cpu, cpu->sp, CPU_DOUBLE, value);
}

uint32_t cpu_pop(struct cpu *cpu)
{
    const uint32_t value = cpu_get_double(cpu, cpu->sp);

    cpu->sp += 4;
    return value;
}

/* ---- Decoding ---- */

/* The formats whose first part has three bytes. The first byte says which it is. */
static void obey_three_bytes(struct cpu *cpu, uint32_t code)
{
    const uint32_t rest = code >> 8;

    cpu->next = cpu->pc + 3;
    switch (code & 0xFF) {
    case 0x0E:
        cpu_format_5(cpu, rest);
        break;
    case 0x4E:
        cpu_format_6(cpu, rest);
        break;
    case 0xCE:
        cpu_format_7(cpu, rest);
        break;
    case 0x2E:
    case 0x6E:
    case 0xAE:
    case 0xEE:
        cpu_format_8(cpu, code);
        break;
    case 0x3E:
        cpu_format_9(cpu, rest);
        break;
    case 0xBE:
        cpu_format_11(cpu, rest);
        break;
    default:
        cpu->trap = CPU_UNDEFINED;
    }
}

/* The formats whose first part has two bytes. */
static void obey_two_bytes(struct cpu *cpu, uint32_t code)
{
    enum {
        NOT_FORMAT_4 = 3u << 2,
        FORMAT_3 = 0x1Fu << 2,
    };

    cpu->next = cpu->pc + 2;
    if ((code & NOT_FORMAT_4) != NOT_FORMAT_4) {
        cpu_format_4(cpu, code);
    } else if ((code & FORMAT_3) != FORMAT_3) {
        cpu_format_2(cpu, code);
    } else {
        cpu_format_3(cpu, code);
    }
}

/* The length is in the lowest two bits of a format with two bytes. There is no length 2, so that
   is for the others. */
static void obey(struct cpu *cpu)
{
    const uint32_t code = cpu_get_double(cpu, cpu->pc);

    if ((code & 3) != 2) {
        obey_two_bytes(cpu, code & 0xFFFF);
        return;
    }
    switch (code & 0xF) {
    case 0x2:
        cpu->next = cpu->pc + 1;
        cpu_format_1(cpu, code & 0xFF);
        break;
    case 0xA:
        cpu->next = cpu->pc + 1;
        cpu_format_0(cpu, code & 0xFF);
        break;
    default:
        obey_three_bytes(cpu, code & 0xFFFFFF);
    }
}

enum cpu_trap cpu_run(struct cpu *cpu, uint32_t limit)
{
    cpu->trap = CPU_NO_TRAP;
    for (uint32_t i = 0; i < limit; i++) {
        const uint32_t sp = cpu->sp;

        obey(cpu);
        if (cpu->trap != CPU_NO_TRAP) {
            cpu->sp = sp;
            break;
        }
        cpu->pc = cpu->next & CPU_ADDRESS_BITS;
    }
    return cpu->trap;
}
