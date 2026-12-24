/* The supervisor calls that a program can make itself. On Acorn's machines these went to Pandora,
   and most of them on to the BBC Micro. Few of Panos's programs use any, and only the calls for the
   screen, the keyboard, OS_BYTE and OS_WORD are here. */
#include "running.h"
#include "running_private.h"

enum {
    OS_INDIRECT = 0, /* the number of the call is in R0 */
    OS_WRCH = 1,
    OS_STRING = 2, /* writes R2 characters from R1 */
    OS_ASCI = 3,   /* the same as OS_WRCH, but a carriage return begins a new line */
    OS_NEWL = 4,
    OS_RDCH = 5,
    OS_BYTE = 6,
    OS_WORD = 7,
    OS_EXIT = 17,
    OS_INLINE = 21, /* writes the string after the call, which begins with its length */
    OS_VERSION = 52,
};

enum {
    INSTRUCTION_SIZE = 2, /* and the number after it */
    VERSION = 0x200,
    OSBYTE_READ_KEY = 129,
    LONGEST_WAIT = 0x7F, /* for each byte of the time. It is tried again after that */
    ESCAPE = 27,
    NO_SUCH_CALL = 254, /* the BBC Micro's error for a bad command */
};

static void write_new_line(void)
{
    Machine_WriteChar('\r');
    Machine_WriteChar('\n');
}

static void write_string(uint32_t address, uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        Machine_WriteChar((uint8_t)cpu_load(&running_cpu, address + i));
    }
}

/* Waits for a key, and puts it in R1. Returns false if it was Escape. */
static bool read_character(void)
{
    uint32_t x;
    uint32_t y;
    uint32_t carry;

    do {
        x = LONGEST_WAIT;
        y = LONGEST_WAIT;
        (void)Machine_OSByte(OSBYTE_READ_KEY, &x, &y, &carry);
    } while (carry != 0 && y != ESCAPE);
    running_cpu.r[1] = carry != 0 ? ESCAPE : x;
    return carry == 0;
}

/* Returns false if it fails. */
static bool os_byte(void)
{
    struct cpu *cpu = &running_cpu;
    uint32_t carry = 0;
    result_t result = Machine_OSByte(cpu->r[1] & 0xFF, &cpu->r[2], &cpu->r[3], &carry);

    cpu->psr = (cpu->psr & ~(uint32_t)CPU_CARRY) | (carry != 0 ? CPU_CARRY : 0);
    return result >= 0;
}

/* Those that don't end the program. Returns false if the call fails. */
static bool obey_call(uint32_t number)
{
    struct cpu *cpu = &running_cpu;

    switch (number) {
    case OS_WRCH:
        Machine_WriteChar((uint8_t)cpu->r[1]);
        return true;
    case OS_STRING:
        write_string(cpu->r[1], cpu->r[2]);
        return true;
    case OS_ASCI:
        if ((cpu->r[1] & 0xFF) == '\r') {
            write_new_line();
        } else {
            Machine_WriteChar((uint8_t)cpu->r[1]);
        }
        return true;
    case OS_NEWL:
        write_new_line();
        return true;
    case OS_RDCH:
        return read_character();
    case OS_BYTE:
        return os_byte();
    case OS_WORD:
        return Machine_OSWord(cpu->r[1] & 0xFF, AT(cpu->r[2] & CPU_ADDRESS_BITS)) >= 0;
    case OS_VERSION:
        cpu->r[1] = VERSION;
        return true;
    default:
        cpu->r[1] = NO_SUCH_CALL;
        return false;
    }
}

/* The flag F says whether the call failed. */
void running_supervisor_call(uint32_t number)
{
    struct cpu *cpu = &running_cpu;

    if (number == OS_INDIRECT) {
        number = cpu->r[0] & 0xFF;
    }
    if (number == OS_EXIT) {
        running_end(0);
        return;
    }
    if (number == OS_INLINE) {
        const uint32_t length = cpu_load(cpu, cpu->pc + INSTRUCTION_SIZE) & 0xFF;

        write_string(cpu->pc + INSTRUCTION_SIZE + 1, length);
        cpu->pc += INSTRUCTION_SIZE + 1 + length;
        return;
    }
    cpu->psr &= ~(uint32_t)CPU_FLAG;
    if (!obey_call(number)) {
        cpu->psr |= CPU_FLAG;
    }
    cpu->pc += INSTRUCTION_SIZE;
}
