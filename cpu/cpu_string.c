/* Strings: format 5. Their operands are always in registers. */
#include "cpu_private.h"

enum {
    REGISTER_COUNT = 0,
    REGISTER_FROM = 1, /* the first string */
    REGISTER_TO = 2,   /* the second */
    REGISTER_TABLE = 3,
    REGISTER_WANTED = 4,
};

enum operation {
    STRING_MOVE = 0,
    STRING_COMPARE = 1,
    SET_CONFIGURATION = 2, /* this isn't for strings */
    STRING_SKIP = 3,
};

struct string_options {
    enum operation operation;
    enum cpu_size size;
    bool translate;
    bool until;    /* stop at an element that is the one in R4, */
    bool as_long;  /* or at one that isn't */
    uint32_t step; /* from one element to the next */
};

static struct string_options options_of(uint32_t code)
{
    enum {
        TRANSLATE = 1u << 7,
        BACKWARDS = 1u << 8,
        MATCH = 3u << 9,
        MATCH_WHILE = 1u << 9,
        MATCH_UNTIL = 3u << 9,
    };
    const struct string_options options = {
        .operation = (enum operation)(code >> 2 & 0xF),
        .size = cpu_size_of(code),
        .translate = (code & TRANSLATE) != 0,
        .until = (code & MATCH) == MATCH_UNTIL,
        .as_long = (code & MATCH) == MATCH_WHILE,
        .step = (code & BACKWARDS) != 0 ? 0 - (uint32_t)cpu_size_of(code) : cpu_size_of(code),
    };

    return options;
}

/* Gets the next element of the first string. */
static uint32_t next_element(const struct cpu *cpu, const struct string_options *options)
{
    const uint32_t element = cpu_get(cpu, cpu->r[REGISTER_FROM], options->size);

    return options->translate ? *cpu_byte(cpu, cpu->r[REGISTER_TABLE] + element) : element;
}

/* Does an option say to stop at this element? */
static bool stops_at(const struct cpu *cpu, const struct string_options *options, uint32_t element)
{
    const bool wanted = element == (cpu->r[REGISTER_WANTED] & cpu_mask(options->size));

    return (options->until && wanted) || (options->as_long && !wanted);
}

/* Deals with one element. Returns false if it is where the instruction ends. */
static bool do_element(struct cpu *cpu, const struct string_options *options)
{
    const uint32_t element = next_element(cpu, options);

    if (stops_at(cpu, options, element)) {
        cpu_set_flag(cpu, CPU_FLAG, true);
        return false;
    }
    if (options->operation == STRING_COMPARE) {
        cpu_compare(cpu, element, cpu_get(cpu, cpu->r[REGISTER_TO], options->size), options->size);
        if ((cpu->psr & CPU_ZERO) == 0) {
            return false;
        }
    } else if (options->operation == STRING_MOVE) {
        cpu_put(cpu, cpu->r[REGISTER_TO], options->size, element);
    }
    cpu->r[REGISTER_FROM] += options->step;
    if (options->operation != STRING_SKIP) {
        cpu->r[REGISTER_TO] += options->step;
    }
    cpu->r[REGISTER_COUNT]--;
    return true;
}

void cpu_format_5(struct cpu *cpu, uint32_t code)
{
    const struct string_options options = options_of(code);

    if (options.operation == SET_CONFIGURATION) {
        cpu->trap = CPU_ILLEGAL;
        return;
    }
    if (options.operation > STRING_SKIP) {
        cpu->trap = CPU_UNDEFINED;
        return;
    }
    cpu_set_flag(cpu, CPU_FLAG, false);
    if (options.operation == STRING_COMPARE) {
        cpu_compare(cpu, 0, 0, options.size);
    }
    bool going = cpu->r[REGISTER_COUNT] != 0;
    while (going) {
        going = do_element(cpu, &options) && cpu->r[REGISTER_COUNT] != 0;
    }
}
