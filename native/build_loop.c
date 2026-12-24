/* Pascal's "for" and "case". A "for" has a label, and ends where the I-code jumps back to that. */
#include "build.h"

enum {
    MOST_NESTED = 64,
    MOST_SWITCHES = 256,
};

/* The loops that this place is inside. */
static struct {
    uint32_t label;
    int32_t top; /* our own labels */
    int32_t exit;
    struct item variable;
    struct node *last;
    int32_t step;
} loops[MOST_NESTED];

static uint32_t loop_count;

static bool has_range; /* for the next loop */
static struct range range;

/* The labels of one "case" that has a number for each place. */
static struct {
    const struct entity *entity;
    int32_t first_label; /* they follow each other */
    uint32_t count;
    bool *are_placed;
} switches[MOST_SWITCHES];

static uint32_t switch_count;

void build_start_loops(void)
{
    loop_count = 0;
    switch_count = 0;
    has_range = false;
}

/* ---- for ---- */

static void set_variable(const struct item *variable, struct node *value)
{
    const struct item from = {.kind = ITEM_VALUE, .node = value, .shape = {.type = TYPE_WORD}};

    build_store(variable, &from);
}

/* The bounds only matter if the loop is gone through at all. */
static void check_bounds(struct node **first, struct node **last)
{
    if (has_range) {
        *first = build_check(*first, range.first, range.last);
        if ((*last)->op != OP_NUMBER || (*last)->value < range.first ||
            (*last)->value > range.last) {
            build_jump_when(IF_ABOVE, tree_binary(OP_SUBTRACT, *last, tree_number(range.first)),
                            tree_number(range.last - range.first), build_fault_label(FAULT_RANGE));
        }
    }
    has_range = false;
}

static void begin_for(void)
{
    const uint32_t label = icode_short();
    struct node *const last = build_keep_long(build_pop_value());
    const int32_t step = build_pop_number();
    struct node *first = build_keep_long(build_pop_value());
    struct node *end = last;
    const struct item variable = build_pop();

    if (loop_count == MOST_NESTED) {
        native_fail("too many loops are inside each other");
        return;
    }
    const int32_t exit = build_new_label();
    build_jump_when(step > 0 ? IF_GREATER : IF_LESS, first, last, exit);
    check_bounds(&first, &end);
    set_variable(&variable, first);
    loops[loop_count].label = label;
    loops[loop_count].exit = exit;
    loops[loop_count].top = build_new_label();
    loops[loop_count].variable = variable;
    loops[loop_count].last = last;
    loops[loop_count].step = step;
    build_label(loops[loop_count].top);
    loop_count++;
}

/* The variable never goes past the last value, as there may be no larger one. */
bool build_end_for(uint32_t label)
{
    if (loop_count == 0 || loops[loop_count - 1].label != label) {
        return false;
    }
    loop_count--;
    const struct item *const variable = &loops[loop_count].variable;
    struct node *const value = build_value_of(variable);
    build_jump_when(IF_EQUAL, value, loops[loop_count].last, loops[loop_count].exit);
    set_variable(variable, tree_binary(OP_ADD, value, tree_number(loops[loop_count].step)));
    build_jump_to(loops[loop_count].top);
    build_label(loops[loop_count].exit);
    return true;
}

/* ---- case ---- */

/* Halves the numbers until one is left. The depth is at most 32.
   NOLINTNEXTLINE(misc-no-recursion) */
static void choose(struct node *value, int32_t first, uint32_t count, int32_t label)
{
    const uint32_t half = count / 2;

    if (count == 1) {
        build_jump_to(label);
        return;
    }
    const int32_t upper = build_new_label();
    build_jump_when(IF_NOT_LESS, value, tree_number(first + (int32_t)half), upper);
    choose(value, first, half, label);
    build_label(upper);
    choose(value, first + (int32_t)half, count - half, label + (int32_t)half);
}

static void begin_switch(void)
{
    const struct entity *const entity = names_find(icode_short());
    struct node *const value = build_keep_long(build_pop_value());

    if (switch_count == MOST_SWITCHES || entity->length == 0) {
        native_fail("a procedure has too many cases");
        return;
    }
    const int32_t first_label = build_new_label();
    for (uint32_t i = 1; i < entity->length; i++) {
        (void)build_new_label();
    }
    switches[switch_count].entity = entity;
    switches[switch_count].count = entity->length;
    switches[switch_count].first_label = first_label;
    switches[switch_count].are_placed = native_allocate(entity->length);
    switch_count++;
    build_jump_when(IF_ABOVE, tree_binary(OP_SUBTRACT, value, tree_number(entity->first)),
                    tree_number((int32_t)entity->length - 1), build_fault_label(FAULT_CASE));
    choose(value, entity->first, entity->length, first_label);
}

static void place_case(void)
{
    const struct entity *const entity = names_find(icode_short());
    const uint32_t number = (uint32_t)(build_pop_number() - entity->first);

    for (uint32_t i = 0; i < switch_count; i++) {
        if (switches[i].entity == entity && number < switches[i].count) {
            switches[i].are_placed[number] = true;
            build_label(switches[i].first_label + (int32_t)number);
            return;
        }
    }
    native_fail("the I-code has a case for no switch");
}

/* Those that the program doesn't have. */
void build_finish_switches(void)
{
    for (uint32_t i = 0; i < switch_count; i++) {
        for (uint32_t j = 0; j < switches[i].count; j++) {
            if (!switches[i].are_placed[j]) {
                build_label(switches[i].first_label + (int32_t)j);
                build_jump_to(build_fault_label(FAULT_CASE));
            }
        }
    }
    switch_count = 0;
}

/* The I-code says that something is wrong, with two numbers and a code. */
static void raise_event(void)
{
    enum {
        NO_SUCH_CASE = 8,
    };

    (void)build_pop();
    (void)build_pop();
    build_jump_to(build_fault_label(icode_short() == NO_SUCH_CASE ? FAULT_CASE : FAULT_RANGE));
}

bool build_loop(enum icode code)
{
    switch (code) {
    case ICODE_FOR:
        begin_for();
        return true;
    case ICODE_FOR_RANGE:
        range = names_range(icode_short());
        has_range = true;
        return true;
    case ICODE_SWITCH:
        begin_switch();
        return true;
    case ICODE_CASE:
        place_case();
        return true;
    case ICODE_EVENT:
        raise_event();
        return true;
    default:
        return false;
    }
}
