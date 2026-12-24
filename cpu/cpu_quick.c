/* Instructions with one operand: those with a constant or a condition in the first part, and those
   that need nothing else. */
#include "cpu_private.h"

/* ---- The registers that aren't general ---- */

/* The numbers that LPR and SPR give them. The rest are for later processors. */
enum {
    OWN_FLAGS = 0, /* the low byte of the processor status register */
    OWN_FRAME = 8,
    OWN_STACK = 9,
    OWN_STATIC = 10,
    OWN_STATUS = 13, /* all of it. This one and the next need supervisor mode */
    OWN_INTERRUPTS = 14,
    OWN_MODULE = 15,
};

static void load_register(struct cpu *cpu, uint32_t number, uint32_t value)
{
    switch (number) {
    case OWN_FLAGS:
        cpu->psr = (cpu->psr & ~0xFFu) | (value & 0xFF);
        break;
    case OWN_FRAME:
        cpu->fp = value & CPU_ADDRESS_BITS;
        break;
    case OWN_STACK:
        cpu->sp = value & CPU_ADDRESS_BITS;
        break;
    case OWN_STATIC:
        cpu->sb = value & CPU_ADDRESS_BITS;
        break;
    case OWN_MODULE:
        cpu->module = value & 0xFFFF;
        break;
    default:
        cpu->trap = CPU_ILLEGAL;
    }
}

static uint32_t store_register(struct cpu *cpu, uint32_t number)
{
    switch (number) {
    case OWN_FLAGS:
        return cpu->psr & 0xFF;
    case OWN_FRAME:
        return cpu->fp;
    case OWN_STACK:
        return cpu->sp;
    case OWN_STATIC:
        return cpu->sb;
    case OWN_MODULE:
        return cpu->module;
    default:
        cpu->trap = CPU_ILLEGAL;
        return 0;
    }
}

/* ---- Format 2 ---- */

/* ACB: adds to a counter, and branches unless it has reached 0. */
static void count(struct cpu *cpu, struct cpu_general general, enum cpu_size size,
                  uint32_t constant)
{
    struct cpu_operand counter;

    cpu_find(cpu, &counter, general, USE_CHANGE, size);
    const uint32_t value = (cpu_read(cpu, &counter, size) + constant) & cpu_mask(size);
    const uint32_t beyond = cpu_next_displacement(cpu);
    cpu_write(cpu, &counter, size, value);
    if (value != 0) {
        cpu->next = cpu->pc + beyond;
    }
}

void cpu_format_2(struct cpu *cpu, uint32_t code)
{
    const enum cpu_size size = cpu_size_of(code);
    const uint32_t number = code >> 7 & 0xF;
    const uint32_t constant = (number ^ 8) - 8; /* from -8 to 7 */
    const struct cpu_general general = cpu_one_operand(cpu, code >> 11);
    struct cpu_operand operand;

    switch (code >> 4 & 7) {
    case 0: /* ADDQ */
        cpu_find(cpu, &operand, general, USE_CHANGE, size);
        cpu_write(cpu, &operand, size,
                  cpu_add(cpu, cpu_read(cpu, &operand, size), constant & cpu_mask(size), 0, size));
        break;
    case 1: /* CMPQ */
        cpu_compare(cpu, constant & cpu_mask(size), cpu_source(cpu, general, size), size);
        break;
    case 2: { /* SPR. If it pushes the stack pointer, that is what it is afterwards */
        cpu_find(cpu, &operand, general, USE_WRITE, size);
        const uint32_t value = store_register(cpu, number);
        if (cpu->trap == CPU_NO_TRAP) {
            cpu_write(cpu, &operand, size, value);
        }
        break;
    }
    case 3: /* S and a condition */
        cpu_result(cpu, general, size, cpu_condition(cpu, number) ? 1 : 0);
        break;
    case 4: /* ACB */
        count(cpu, general, size, constant);
        break;
    case 5: /* MOVQ */
        cpu_result(cpu, general, size, constant);
        break;
    default: /* LPR */
        load_register(cpu, number, cpu_source(cpu, general, size));
    }
}

/* ---- Format 3 ---- */

/* BICPSR and BISPSR. A word has flags that only a supervisor can change. */
static void change_flags(struct cpu *cpu, uint32_t value, enum cpu_size size, bool set)
{
    if (size != CPU_BYTE) {
        cpu->trap = CPU_ILLEGAL;
        return;
    }
    cpu->psr = set ? cpu->psr | value : cpu->psr & ~value;
}

/* These are only for double words. */
static void go_to(struct cpu *cpu, struct cpu_general general, uint32_t operation)
{
    const uint32_t address = cpu_find_address(cpu, general);

    if (operation == 0) { /* CXPD */
        cpu_call(cpu, cpu_get_double(cpu, address));
        return;
    }
    if (operation == 12) { /* JSR */
        cpu_push(cpu, cpu->next);
    }
    cpu->next = address;
}

void cpu_format_3(struct cpu *cpu, uint32_t code)
{
    const enum cpu_size size = cpu_size_of(code);
    const uint32_t operation = code >> 7 & 0xF;
    const struct cpu_general general = cpu_one_operand(cpu, code >> 11);

    switch (operation) {
    case 0:  /* CXPD */
    case 4:  /* JUMP */
    case 12: /* JSR */
        if (size == CPU_DOUBLE) {
            go_to(cpu, general, operation);
        } else {
            cpu->trap = CPU_UNDEFINED;
        }
        break;
    case 2: /* BICPSR */
    case 6: /* BISPSR */
        change_flags(cpu, cpu_source(cpu, general, size), size, operation == 6);
        break;
    case 10: { /* ADJSP */
        const uint32_t room = cpu_extend(cpu_source(cpu, general, size), size);
        cpu->sp -= room;
        break;
    }
    case 14: /* CASE */
        cpu->next = cpu->pc + cpu_extend(cpu_source(cpu, general, size), size);
        break;
    default:
        cpu->trap = CPU_UNDEFINED;
    }
}
