/* Where the operands of an instruction are. */
#include "cpu_private.h"

/* The addressing modes. 0 to 7 are registers, and 8 to 15 are addresses beyond those. */
enum {
    MODE_BEYOND_REGISTER = 8,
    MODE_THROUGH_FRAME = 16, /* what is there is an address, and this is beyond that */
    MODE_THROUGH_STACK = 17,
    MODE_THROUGH_STATIC = 18,
    MODE_CONSTANT = 20,
    MODE_ABSOLUTE = 21,
    MODE_EXTERNAL = 22, /* through the link table of the module */
    MODE_TOP_OF_STACK = 23,
    MODE_FRAME = 24,
    MODE_STACK = 25,
    MODE_STATIC = 26,
    MODE_PROGRAM = 27,
    MODE_INDEXED = 28, /* and the next three, for elements of 1, 2, 4 and 8 bytes */
};

/* ---- The parts of an instruction ---- */

uint32_t cpu_next_byte(struct cpu *cpu)
{
    return *cpu_byte(cpu, cpu->next++);
}

/* A displacement has its highest byte first, and one, two or four of them. The highest bits say
   how many. */
uint32_t cpu_next_displacement(struct cpu *cpu)
{
    uint32_t value = cpu_next_byte(cpu);

    if ((value & 0x80) == 0) {
        return (value ^ 0x40) - 0x40;
    }
    if ((value & 0x40) == 0) {
        value = (value & 0x3F) << 8 | cpu_next_byte(cpu);
        return (value ^ 0x2000) - 0x2000;
    }
    value &= 0x3F;
    for (int i = 0; i < 3; i++) {
        value = value << 8 | cpu_next_byte(cpu);
    }
    return (value ^ 0x20000000) - 0x20000000;
}

/* A constant has its highest byte first too. */
static uint32_t next_constant(struct cpu *cpu, uint32_t size)
{
    uint32_t value = 0;

    for (uint32_t i = 0; i < size; i++) {
        value = value << 8 | cpu_next_byte(cpu);
    }
    return value;
}

struct cpu_general cpu_one_operand(struct cpu *cpu, uint32_t mode)
{
    struct cpu_general general = {.mode = (uint8_t)(mode & 0x1F), .index = 0};

    if (general.mode >= MODE_INDEXED) {
        general.index = (uint8_t)cpu_next_byte(cpu);
    }
    return general;
}

struct cpu_pair cpu_two_operands(struct cpu *cpu, uint32_t modes)
{
    struct cpu_pair pair;

    pair.first = cpu_one_operand(cpu, modes >> 5);
    pair.second = cpu_one_operand(cpu, modes);
    return pair;
}

/* ---- Addresses ---- */

/* The address of an operand in one of the modes that have a displacement or two. */
static uint32_t find_beyond(struct cpu *cpu, uint32_t mode)
{
    const uint32_t beyond = cpu_next_displacement(cpu);

    switch (mode) {
    case MODE_THROUGH_FRAME:
        return cpu_get_double(cpu, cpu->fp + beyond) + cpu_next_displacement(cpu);
    case MODE_THROUGH_STACK:
        return cpu_get_double(cpu, cpu->sp + beyond) + cpu_next_displacement(cpu);
    case MODE_THROUGH_STATIC:
        return cpu_get_double(cpu, cpu->sb + beyond) + cpu_next_displacement(cpu);
    case MODE_ABSOLUTE:
        return beyond;
    case MODE_EXTERNAL: {
        const uint32_t links = cpu_get_double(cpu, cpu->module + 4);
        return cpu_get_double(cpu, links + (4 * beyond)) + cpu_next_displacement(cpu);
    }
    case MODE_FRAME:
        return cpu->fp + beyond;
    case MODE_STACK:
        return cpu->sp + beyond;
    case MODE_STATIC:
        return cpu->sb + beyond;
    case MODE_PROGRAM:
        return cpu->pc + beyond;
    default:
        return cpu->r[mode - MODE_BEYOND_REGISTER] + beyond;
    }
}

/* An address without an index. A register holds the address. */
static uint32_t find_base(struct cpu *cpu, uint32_t mode)
{
    if (mode < MODE_BEYOND_REGISTER) {
        return cpu->r[mode];
    }
    if (mode == MODE_TOP_OF_STACK) {
        return cpu->sp;
    }
    if (mode == MODE_CONSTANT) {
        return cpu->next;
    }
    return find_beyond(cpu, mode);
}

uint32_t cpu_find_address(struct cpu *cpu, struct cpu_general general)
{
    if (general.mode < MODE_INDEXED) {
        return find_base(cpu, general.mode);
    }
    const uint32_t index = cpu->r[general.index & 7] << (general.mode - MODE_INDEXED);
    return find_base(cpu, general.index >> 3) + index;
}

/* ---- Operands ---- */

/* The top of the stack is popped if it is read, and pushed if it is written. If it is both, the
   stack stays as it is. */
static uint32_t find_top_of_stack(struct cpu *cpu, enum cpu_use use, uint32_t size)
{
    uint32_t address = cpu->sp;

    if (use == USE_READ) {
        cpu->sp += size;
    } else if (use == USE_WRITE) {
        address -= size;
        cpu->sp = address;
    }
    return address;
}

void cpu_find(struct cpu *cpu, struct cpu_operand *operand, struct cpu_general general,
              enum cpu_use use, uint32_t size)
{
    operand->number = general.mode & 7;
    operand->place = PLACE_MEMORY;
    if (general.mode < MODE_BEYOND_REGISTER && use != USE_ADDRESS) {
        operand->place = PLACE_REGISTER;
    } else if (general.mode == MODE_TOP_OF_STACK) {
        operand->address = find_top_of_stack(cpu, use, size);
    } else if (general.mode == MODE_CONSTANT && use == USE_READ) {
        operand->place = PLACE_CONSTANT;
        operand->constant[0] = next_constant(cpu, size > 4 ? 4 : size);
        operand->constant[1] = size > 4 ? next_constant(cpu, 4) : 0;
    } else {
        operand->address = cpu_find_address(cpu, general);
    }
}

/* Reads a number, with zeros above it. */
uint32_t cpu_read(const struct cpu *cpu, const struct cpu_operand *operand, enum cpu_size size)
{
    switch (operand->place) {
    case PLACE_REGISTER:
        return cpu->r[operand->number] & cpu_mask(size);
    case PLACE_CONSTANT:
        return operand->constant[0];
    default:
        return cpu_get(cpu, operand->address, size);
    }
}

/* The bits of a register above the number stay as they were. */
void cpu_write(struct cpu *cpu, const struct cpu_operand *operand, enum cpu_size size,
               uint32_t value)
{
    if (operand->place == PLACE_REGISTER) {
        uint32_t *to = &cpu->r[operand->number];

        *to = (*to & ~cpu_mask(size)) | (value & cpu_mask(size));
        return;
    }
    cpu_put(cpu, operand->address, size, value);
}

uint32_t cpu_source(struct cpu *cpu, struct cpu_general general, enum cpu_size size)
{
    struct cpu_operand operand;

    cpu_find(cpu, &operand, general, USE_READ, size);
    return cpu_read(cpu, &operand, size);
}

void cpu_result(struct cpu *cpu, struct cpu_general general, enum cpu_size size, uint32_t value)
{
    struct cpu_operand operand;

    cpu_find(cpu, &operand, general, USE_WRITE, size);
    cpu_write(cpu, &operand, size, value);
}
