/* Branches, calls, and what they do to the stack. These have no operands in the usual way: what
   they need follows the first byte. */
#include "cpu_private.h"

/* ---- Branches ---- */

/* Is one of the conditions that a branch can have true? Each odd one is the opposite of the one
   before it. */
bool cpu_condition(const struct cpu *cpu, uint32_t condition)
{
    const uint32_t psr = cpu->psr;
    bool is_true;

    switch (condition >> 1) {
    case 0: /* EQ and NE */
        is_true = (psr & CPU_ZERO) != 0;
        break;
    case 1: /* CS and CC */
        is_true = (psr & CPU_CARRY) != 0;
        break;
    case 2: /* HI and LS */
        is_true = (psr & CPU_LOW) != 0;
        break;
    case 3: /* GT and LE */
        is_true = (psr & CPU_NEGATIVE) != 0;
        break;
    case 4: /* FS and FC */
        is_true = (psr & CPU_FLAG) != 0;
        break;
    case 5: /* LO and HS */
        is_true = (psr & (CPU_LOW | CPU_ZERO)) == 0;
        break;
    case 6: /* LT and GE */
        is_true = (psr & (CPU_NEGATIVE | CPU_ZERO)) == 0;
        break;
    default: /* always and never */
        is_true = true;
    }
    return is_true == ((condition & 1) == 0);
}

void cpu_format_0(struct cpu *cpu, uint32_t code)
{
    const uint32_t beyond = cpu_next_displacement(cpu);

    if (cpu_condition(cpu, code >> 4)) {
        cpu->next = cpu->pc + beyond;
    }
}

/* ---- Modules ---- */

/* A module's number is the address of its entry: its data, its links and its code. */
static void enter_module(struct cpu *cpu, uint32_t module)
{
    cpu->module = module & 0xFFFF;
    cpu->sb = cpu_get_double(cpu, cpu->module) & CPU_ADDRESS_BITS;
}

/* The lower half of a procedure's descriptor is its module, and the upper half is where it is in
   the module's code. The caller's module takes four bytes of the stack, but only two are written.
 */
void cpu_call(struct cpu *cpu, uint32_t descriptor)
{
    cpu->sp -= 4;
    cpu_put(cpu, cpu->sp, CPU_WORD, cpu->module);
    cpu_push(cpu, cpu->next);
    enter_module(cpu, descriptor);
    cpu->next = cpu_get_double(cpu, cpu->module + 8) + (descriptor >> 16);
}

/* CXP: calls a procedure through the module's links. */
static void call_linked(struct cpu *cpu)
{
    const uint32_t number = cpu_next_displacement(cpu);
    const uint32_t links = cpu_get_double(cpu, cpu->module + 4);

    cpu_call(cpu, cpu_get_double(cpu, links + (4 * number)));
}

/* RET and RXP. The arguments go from the stack after the return address. */
static void leave(struct cpu *cpu, bool other_module)
{
    const uint32_t arguments = cpu_next_displacement(cpu);

    cpu->next = cpu_pop(cpu);
    if (other_module) {
        enter_module(cpu, cpu_pop(cpu));
    }
    cpu->sp += arguments;
}

/* ---- Registers on the stack ---- */

/* Pushes the registers in a list. The lowest bit is for R0. */
static void save(struct cpu *cpu, uint32_t list)
{
    for (uint32_t i = 0; i < 8; i++) {
        if ((list >> i & 1) != 0) {
            cpu_push(cpu, cpu->r[i]);
        }
    }
}

/* Pops them. Here the lowest bit is for R7. */
static void restore(struct cpu *cpu, uint32_t list)
{
    for (uint32_t i = 0; i < 8; i++) {
        if ((list >> i & 1) != 0) {
            cpu->r[7 - i] = cpu_pop(cpu);
        }
    }
}

static void enter(struct cpu *cpu)
{
    const uint32_t list = cpu_next_byte(cpu);
    const uint32_t room = cpu_next_displacement(cpu);

    cpu_push(cpu, cpu->fp);
    cpu->fp = cpu->sp;
    cpu->sp -= room;
    save(cpu, list);
}

static void exit_frame(struct cpu *cpu)
{
    restore(cpu, cpu_next_byte(cpu));
    cpu->sp = cpu->fp;
    cpu->fp = cpu_pop(cpu);
}

/* ---- Format 1 ---- */

/* The instructions that do nothing here but trap. */
static enum cpu_trap trap_of(const struct cpu *cpu, uint32_t operation)
{
    switch (operation) {
    case 0x4: /* RETT */
    case 0x5: /* RETI */
        return CPU_ILLEGAL;
    case 0xD: /* FLAG */
        return (cpu->psr & CPU_FLAG) != 0 ? CPU_FLAG_SET : CPU_NO_TRAP;
    case 0xE: /* SVC */
        return CPU_SUPERVISOR_CALL;
    case 0xF: /* BPT */
        return CPU_BREAKPOINT;
    default: /* NOP, WAIT and DIA */
        return CPU_NO_TRAP;
    }
}

void cpu_format_1(struct cpu *cpu, uint32_t code)
{
    const uint32_t operation = code >> 4;

    switch (operation) {
    case 0x0: { /* BSR */
        const uint32_t beyond = cpu_next_displacement(cpu);
        cpu_push(cpu, cpu->next);
        cpu->next = cpu->pc + beyond;
        break;
    }
    case 0x1: /* RET */
        leave(cpu, false);
        break;
    case 0x2: /* CXP */
        call_linked(cpu);
        break;
    case 0x3: /* RXP */
        leave(cpu, true);
        break;
    case 0x6: /* SAVE */
        save(cpu, cpu_next_byte(cpu));
        break;
    case 0x7: /* RESTORE */
        restore(cpu, cpu_next_byte(cpu));
        break;
    case 0x8: /* ENTER */
        enter(cpu);
        break;
    case 0x9: /* EXIT */
        exit_frame(cpu);
        break;
    default:
        cpu->trap = trap_of(cpu, operation);
    }
}
