/* I-code's instructions that only Pascal needs, but for sets, texts and loops. */
#include "build.h"

enum {
    MOST_WITHS = 256,
};

/* The records of "with", by the numbers that the front end gives them. */
static struct item withs[MOST_WITHS];

/* ---- with ---- */

static uint32_t read_with(void)
{
    const uint32_t number = icode_short();

    if (number >= MOST_WITHS) {
        native_fail("a procedure has too many withs");
        return 0;
    }
    return number;
}

/* The record stays the same, even if a pointer to it changes. */
static void begin_with(void)
{
    struct item item = build_pop();

    item.node = build_keep_long(item.node);
    withs[read_with()] = item;
}

/* ---- Arithmetic ---- */

static struct node *keep(struct node *value)
{
    return tree_is_plain(value) ? value : build_load(build_keep(value));
}

static struct node *is_negative(struct node *value)
{
    struct node *const node = tree_binary(OP_COMPARE, value, tree_number(0));

    node->type = TYPE_WORD;
    node->value = IF_LESS;
    return node;
}

/* What is left after a division, but never negative. The divisor must be more than 0. */
static void take_modulus(void)
{
    struct node *const divisor = keep(build_pop_value());
    struct node *const value = build_pop_value();

    if (divisor->op != OP_NUMBER || divisor->value <= 0) {
        build_jump_when(IF_NOT_GREATER, divisor, tree_number(0), build_fault_label(FAULT_MODULUS));
    } else if ((divisor->value & (divisor->value - 1)) == 0) {
        build_push_value(tree_binary(OP_AND, value, tree_number(divisor->value - 1)));
        return;
    }
    struct node *const left = keep(tree_binary(OP_REMAINDER, value, divisor));
    struct node *const mask = tree_unary(OP_NEGATE, TYPE_WORD, is_negative(left));
    build_push_value(tree_binary(OP_ADD, left, tree_binary(OP_AND, divisor, mask)));
}

/* A real number is changed by the library. */
static void push_real_result(const char *name, struct node *value)
{
    struct entity *const result = names_new_local(build_procedure(), TYPE_DOUBLE);
    struct statement *const statement = build_library_call(name, 1, &value);

    statement->type = TYPE_DOUBLE;
    statement->result = result;
    build_push_value(build_load(result));
}

static void take_absolute(void)
{
    struct node *const value = build_pop_value();

    if (type_is_real(value->type)) {
        push_real_result("fabs", value);
        return;
    }
    struct node *const kept = keep(value);
    struct node *const mask = keep(tree_unary(OP_NEGATE, TYPE_WORD, is_negative(kept)));
    build_push_value(tree_binary(OP_SUBTRACT, tree_binary(OP_XOR, kept, mask), mask));
}

/* The only power in Pascal is a square. */
static void raise(void)
{
    if (build_pop_number() != 2) {
        native_fail("the I-code has a power that isn't a square");
    }
    struct node *const value = keep(build_pop_value());
    build_push_value(tree_binary(OP_MULTIPLY, value, value));
}

/* The library sees to numbers that are too large. */
static void make_integer(const char *name)
{
    struct node *const value = tree_to_real(build_pop_value());

    build_push_value(build_library_value(name, 1, &value));
}

/* ---- Checks ---- */

static void check_range(void)
{
    const struct range range = names_range(icode_short());

    if (build_is_set(build_top())) {
        build_check_set(&range);
        return;
    }
    build_push_value(build_check(build_pop_value(), range.first, range.last));
}

static void check_index(void)
{
    struct node *const last = build_pop_value();
    struct node *const first = build_pop_value();

    build_push_value(build_check_index(build_pop_value(), first, last));
}

/* ---- Arrays whose bounds are parameters ---- */

/* The parameter has the address that element 0 would have. The array is copied to the stack, and
   the parameter then has that address for the copy. */
static void copy_array(void)
{
    struct node *const distance = build_keep_long(build_pop_value());
    struct node *const size = build_pop_value();
    const struct item parameter = build_pop();
    struct node *const address = build_value_of(&parameter);
    struct statement *const reserve = build_statement(DO_RESERVE);
    struct entity *const place = names_new_local(build_procedure(), TYPE_WORD);

    reserve->a = tree_binary(OP_AND, tree_binary(OP_ADD, size, tree_number(15)), tree_number(-16));
    reserve->type = TYPE_WORD;
    reserve->result = place;
    build_procedure()->has_reserved = true;
    struct node *const nodes[] = {
        build_load(place),
        tree_binary(OP_ADD, address, distance),
        size,
    };
    (void)build_library_call("native copy", 3, nodes);
    const struct item copy = {
        .kind = ITEM_VALUE,
        .node = tree_binary(OP_SUBTRACT, build_load(place), distance),
        .shape = {.type = TYPE_WORD},
    };
    build_store(&parameter, &copy);
}

/* ---- All of them ---- */

static bool build_arithmetic(enum icode code)
{
    switch (code) {
    case ICODE_MODULUS:
        take_modulus();
        return true;
    case ICODE_ROUND:
        make_integer("native round");
        return true;
    case ICODE_TO_WORD:
        make_integer("native trunc");
        return true;
    case ICODE_ABSOLUTE:
        take_absolute();
        return true;
    case ICODE_RAISE:
    case ICODE_RAISE_REAL:
        raise();
        return true;
    case ICODE_BOOLEAN:
        return true; /* it is a word on the stack already */
    default:
        return false;
    }
}

bool build_pascal(enum icode code)
{
    switch (code) {
    case ICODE_SHORT_NUMBER:
        build_push_value(tree_number((int32_t)icode_byte()));
        return true;
    case ICODE_WITH:
        begin_with();
        return true;
    case ICODE_USE_WITH:
        build_push(&withs[read_with()]);
        return true;
    case ICODE_END_WITH:
        (void)icode_short();
        return true;
    case ICODE_CHECK_RANGE:
        check_range();
        return true;
    case ICODE_CHECK_INDEX:
        check_index();
        return true;
    case ICODE_COPY_ARRAY:
        copy_array();
        return true;
    case ICODE_POINTER:
        build_push_value(build_check_not_nil(build_pop_value()));
        return true;
    default:
        return build_arithmetic(code);
    }
}
