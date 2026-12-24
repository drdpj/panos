/* The operands of floating point instructions. A register is one of the unit's own. */
#include "cpu_float.h"

void cpu_find_float(struct cpu *cpu, struct cpu_operand *operand, struct cpu_general general,
                    enum cpu_use use, bool is_double)
{
    cpu_find(cpu, operand, general, use, is_double ? 8 : 4);
}

/* A double in memory has its low half first, but a constant has its high half first. The unit gives
   0 for a double in an odd register. */
struct cpu_raw cpu_read_float(const struct cpu *cpu, const struct cpu_operand *operand,
                              bool is_double)
{
    struct cpu_raw value = {0, 0};

    if (operand->place == PLACE_CONSTANT) {
        value.low = operand->constant[is_double ? 1 : 0];
        value.high = operand->constant[0];
    } else if (operand->place == PLACE_MEMORY) {
        value.low = cpu_get_double(cpu, operand->address);
        value.high = is_double ? cpu_get_double(cpu, operand->address + 4) : 0;
    } else if (!is_double) {
        value.low = cpu->f[operand->number];
    } else if (operand->number % 2 == 0) {
        value.low = cpu->f[operand->number];
        value.high = cpu->f[operand->number + 1];
    }
    return value;
}

/* The unit doesn't write a double to an odd register. */
void cpu_write_float(struct cpu *cpu, const struct cpu_operand *operand, bool is_double,
                     struct cpu_raw value)
{
    if (operand->place == PLACE_MEMORY) {
        cpu_put(cpu, operand->address, CPU_DOUBLE, value.low);
        if (is_double) {
            cpu_put(cpu, operand->address + 4, CPU_DOUBLE, value.high);
        }
    } else if (!is_double) {
        cpu->f[operand->number] = value.low;
    } else if (operand->number % 2 == 0) {
        cpu->f[operand->number] = value.low;
        cpu->f[operand->number + 1] = value.high;
    }
}

struct cpu_raw cpu_float_source(struct cpu *cpu, struct cpu_general general, bool is_double)
{
    struct cpu_operand operand;

    cpu_find_float(cpu, &operand, general, USE_READ, is_double);
    return cpu_read_float(cpu, &operand, is_double);
}
