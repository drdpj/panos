/* I-code's instructions for Pascal's sets. A set has 256 bits, in 8 words. One that is written with
   constants is made now, and otherwise the library does the work. */
#include "build.h"

enum {
    WORDS = 8,
    BITS = 256,
    BYTES = 32,
};

bool build_is_set(const struct item *item)
{
    return item->shape.type == TYPE_SET;
}

static void push_bits(const uint32_t *bits)
{
    const struct item item = {
        .kind = ITEM_VALUE,
        .shape = names_shape(TYPE_SET),
        .bits = bits,
    };

    build_push(&item);
}

struct node *build_set_address(const struct item *item)
{
    return item->bits ? tree_address(data_bits(item->bits, WORDS), 0) : item->node;
}

/* A set of our own, with the same in it. */
static struct item make_temporary(const struct item *item)
{
    if (item->is_temporary) {
        return *item;
    }
    struct entity *const entity = names_new_local(build_procedure(), TYPE_SET);
    const struct item result = {
        .kind = ITEM_PLACE,
        .node = tree_address(entity, 0),
        .shape = entity->shape,
        .is_temporary = true,
    };
    struct statement *const statement = build_statement(DO_COPY);
    statement->a = result.node;
    statement->b = build_set_address(item);
    statement->value = BYTES;
    return result;
}

/* ---- Making sets ---- */

static bool is_element(const struct node *node)
{
    return node->op == OP_NUMBER && (uint32_t)node->value < BITS;
}

static void add_known(const uint32_t *old, int32_t first, int32_t last)
{
    uint32_t *const bits = native_allocate(BYTES);

    for (uint32_t i = 0; i < WORDS; i++) {
        bits[i] = old[i];
    }
    for (int32_t i = first; i <= last; i++) {
        bits[i / 32] |= 1u << (i % 32);
    }
    push_bits(bits);
}

static void add_elements(struct node *first, struct node *last)
{
    const struct item set = build_pop();

    if (set.bits && is_element(first) && is_element(last)) {
        add_known(set.bits, first->value, last->value);
        return;
    }
    const struct item result = make_temporary(&set);
    struct node *const nodes[] = {result.node, first, last};
    (void)build_library_call("native set add", 3, nodes);
    build_push(&result);
}

static void add_element(void)
{
    struct node *element = build_pop_value();

    if (!tree_is_plain(element)) {
        element = build_load(build_keep(element)); /* it is used twice */
    }
    add_elements(element, element);
}

/* ---- Operations ---- */

static uint32_t work_out(enum icode code, uint32_t a, uint32_t b)
{
    if (code == ICODE_ADD) {
        return a | b;
    }
    return code == ICODE_MULTIPLY ? a & b : a & ~b;
}

static const char *name_of(enum icode code)
{
    if (code == ICODE_ADD) {
        return "native set join";
    }
    return code == ICODE_MULTIPLY ? "native set common" : "native set remove";
}

void build_push_set_operation(enum icode code, const struct item *a, const struct item *b)
{
    if (code != ICODE_ADD && code != ICODE_SUBTRACT && code != ICODE_MULTIPLY) {
        native_fail("sets can't be used like that");
        return;
    }
    if (a->bits && b->bits) {
        uint32_t *const bits = native_allocate(BYTES);

        for (uint32_t i = 0; i < WORDS; i++) {
            bits[i] = work_out(code, a->bits[i], b->bits[i]);
        }
        push_bits(bits);
        return;
    }
    const struct item result = make_temporary(a);
    struct node *const nodes[] = {result.node, build_set_address(b)};
    (void)build_library_call(name_of(code), 2, nodes);
    build_push(&result);
}

/* For a <= b, all of a must be in b. */
void build_compare_sets(struct node **left, struct node **right, enum condition *condition)
{
    const bool is_other_way = *condition == IF_NOT_LESS || *condition == IF_LESS;
    struct node *const nodes[] = {
        is_other_way ? *right : *left,
        is_other_way ? *left : *right,
        tree_number(BYTES),
    };

    if (*condition == IF_EQUAL || *condition == IF_NOT_EQUAL) {
        *left = build_library_value("native order", 3, nodes);
    } else {
        *left = build_library_value("native set within", 2, nodes);
        *condition =
            *condition == IF_NOT_LESS || *condition == IF_NOT_GREATER ? IF_NOT_EQUAL : IF_EQUAL;
    }
    *right = tree_number(0);
}

/* All elements must be in the range. */
void build_check_set(const struct range *range)
{
    uint32_t *const bits = native_allocate(BYTES);
    struct item set = build_pop();
    bool is_good = set.bits != 0;

    for (int32_t i = range->first < 0 ? 0 : range->first; i <= range->last && i < BITS; i++) {
        bits[i / 32] |= 1u << (i % 32);
    }
    for (uint32_t i = 0; i < WORDS && is_good; i++) {
        is_good = (set.bits[i] & ~bits[i]) == 0;
    }
    if (!is_good) {
        struct node *const nodes[] = {
            build_set_address(&set),
            tree_address(data_bits(bits, WORDS), 0),
        };

        build_jump_when(IF_EQUAL, build_library_value("native set within", 2, nodes),
                        tree_number(0), build_fault_label(FAULT_RANGE));
    }
    build_push(&set);
}

/* ---- Is it in the set? ---- */

static struct node *compare(enum condition condition, struct node *a, struct node *b)
{
    struct node *const node = tree_binary(OP_COMPARE, a, b);

    node->type = TYPE_WORD;
    node->value = (int32_t)condition;
    return node;
}

/* Whether the elements of a set follow each other. */
static bool is_run(const uint32_t *bits, int32_t *first, int32_t *last)
{
    uint32_t count = 0;

    for (int32_t i = 0; i < BITS; i++) {
        if ((bits[i / 32] >> (i % 32) & 1) != 0) {
            *first = count == 0 ? i : *first;
            *last = i;
            count++;
        }
    }
    return count != 0 && (uint32_t)(*last - *first) + 1 == count;
}

static void find_in_set(void)
{
    const struct item set = build_pop();
    struct node *element = build_pop_value();
    int32_t first = 0;
    int32_t last = 0;

    if (!tree_is_plain(element)) {
        element = build_load(build_keep(element));
    }
    if (set.bits && is_run(set.bits, &first, &last)) {
        build_push_value(compare(IF_NOT_ABOVE,
                                 tree_binary(OP_SUBTRACT, element, tree_number(first)),
                                 tree_number(last - first)));
        return;
    }
    /* The byte that has its bit, or a wrong one if it is too large. Then the comparison is 0. */
    struct node *const place = tree_binary(
        OP_AND, tree_binary(OP_SHIFT_RIGHT, element, tree_number(3)), tree_number(BYTES - 1));
    struct node *const byte =
        tree_load(TYPE_BYTE, tree_binary(OP_ADD, build_set_address(&set), place));
    struct node *const bit =
        tree_binary(OP_SHIFT_RIGHT, byte, tree_binary(OP_AND, element, tree_number(7)));
    build_push_value(tree_binary(OP_AND, bit, compare(IF_BELOW, element, tree_number(BITS))));
}

bool build_set(enum icode code)
{
    static const uint32_t nothing[WORDS];
    struct node *last;

    switch (code) {
    case ICODE_EMPTY_SET:
        push_bits(nothing);
        return true;
    case ICODE_ADD_ELEMENT:
        add_element();
        return true;
    case ICODE_ADD_RANGE:
        last = build_pop_value();
        add_elements(build_pop_value(), last);
        return true;
    case ICODE_IS_IN:
    case ICODE_IS_IN_FOR_JUMP:
        find_in_set();
        return true;
    default:
        return false;
    }
}
