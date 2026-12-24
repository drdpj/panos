/* Making trees. What can be worked out now is. */
#include "native.h"

static struct node *make(enum op op, enum type type, struct node *a, struct node *b)
{
    struct node *const node = native_allocate(sizeof *node);

    node->op = op;
    node->type = type;
    node->a = a;
    node->b = b;
    return node;
}

struct node *tree_number(int32_t value)
{
    struct node *const node = make(OP_NUMBER, TYPE_WORD, 0, 0);

    node->value = value;
    return node;
}

struct node *tree_address(struct entity *entity, int32_t more)
{
    struct node *const node = make(OP_ADDRESS, TYPE_WORD, 0, 0);

    node->entity = entity;
    node->value = more;
    return node;
}

struct node *tree_load(enum type type, struct node *address)
{
    return make(OP_LOAD, type, address, 0);
}

struct node *tree_unary(enum op op, enum type type, struct node *a)
{
    if (a->op == OP_NUMBER && type == TYPE_WORD) {
        return tree_number(op == OP_NOT ? ~a->value : (int32_t)(0u - (uint32_t)a->value));
    }
    return make(op, type, a, 0);
}

struct node *tree_to_real(struct node *a)
{
    return type_is_real(a->type) ? a : make(OP_TO_REAL, TYPE_DOUBLE, a, 0);
}

struct node *tree_to_word(struct node *a)
{
    return type_is_real(a->type) ? make(OP_TO_WORD, TYPE_WORD, a, 0) : a;
}

/* ---- Numbers ---- */

/* Works out what two numbers make. Returns false if that must wait until the program runs. */
static bool work_out(enum op op, uint32_t a, uint32_t b, uint32_t *result)
{
    switch (op) {
    case OP_ADD:
        *result = a + b;
        return true;
    case OP_SUBTRACT:
        *result = a - b;
        return true;
    case OP_MULTIPLY:
        *result = a * b;
        return true;
    case OP_AND:
        *result = a & b;
        return true;
    case OP_OR:
        *result = a | b;
        return true;
    case OP_XOR:
        *result = a ^ b;
        return true;
    case OP_SHIFT_LEFT:
        *result = b < 32 ? a << b : 0;
        return true;
    case OP_SHIFT_RIGHT:
        *result = b < 32 ? a >> b : 0;
        return true;
    default:
        return false;
    }
}

/* The power of 2 that a number is, or -1. */
static int32_t power_of(int32_t number)
{
    const uint32_t bits = (uint32_t)number;

    if (bits == 0 || (bits & (bits - 1)) != 0) {
        return -1;
    }
    return __builtin_ctz(bits);
}

/* An operation with a number after it, if there is something simpler. Otherwise null.
   NOLINTNEXTLINE(misc-no-recursion): tree_binary gets something simpler each time */
static struct node *simplify(enum op op, struct node *a, int32_t number)
{
    if (number == 0 && (op == OP_ADD || op == OP_SUBTRACT || op == OP_OR || op == OP_XOR ||
                        op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT)) {
        return a;
    }
    if (number == 1 && (op == OP_MULTIPLY || op == OP_DIVIDE || op == OP_DIVIDE_UNSIGNED)) {
        return a;
    }
    if (op == OP_SUBTRACT && number != INT32_MIN) {
        return tree_binary(OP_ADD, a, tree_number(-number));
    }
    if (op == OP_ADD && a->op == OP_ADDRESS) {
        return tree_address(a->entity, a->value + number);
    }
    if (op == OP_ADD && a->op == OP_ADD && a->b->op == OP_NUMBER) {
        const uint32_t sum = (uint32_t)a->b->value + (uint32_t)number;

        return tree_binary(OP_ADD, a->a, tree_number((int32_t)sum));
    }
    if (power_of(number) > 0) {
        if (op == OP_MULTIPLY) {
            return tree_binary(OP_SHIFT_LEFT, a, tree_number(power_of(number)));
        }
        if (op == OP_DIVIDE_UNSIGNED) {
            return tree_binary(OP_SHIFT_RIGHT, a, tree_number(power_of(number)));
        }
        if (op == OP_REMAINDER_UNSIGNED) {
            return tree_binary(OP_AND, a, tree_number(number - 1));
        }
    }
    return 0;
}

static bool order_does_not_matter(enum op op)
{
    return op == OP_ADD || op == OP_MULTIPLY || op == OP_AND || op == OP_OR || op == OP_XOR;
}

/* Whether a tree is only a number, a variable or an address. */
static bool is_leaf(const struct node *node)
{
    return node->op == OP_NUMBER || node->op == OP_ADDRESS ||
           (node->op == OP_LOAD && node->a->op == OP_ADDRESS);
}

/* NOLINTNEXTLINE(misc-no-recursion): simplify only calls this with something simpler */
struct node *tree_binary(enum op op, struct node *a, struct node *b)
{
    if (type_is_real(a->type) || type_is_real(b->type)) {
        return make(op, TYPE_DOUBLE, tree_to_real(a), tree_to_real(b));
    }
    if (a->op == OP_NUMBER && b->op == OP_NUMBER) {
        uint32_t result = 0;

        if (work_out(op, (uint32_t)a->value, (uint32_t)b->value, &result)) {
            return tree_number((int32_t)result);
        }
    }
    /* The larger one is worked out first, and a number is always second. */
    if (order_does_not_matter(op) && (a->op == OP_NUMBER || (is_leaf(a) && !is_leaf(b)))) {
        struct node *const first = b;

        b = a;
        a = first;
    }
    if (b->op == OP_NUMBER) {
        struct node *const simpler = simplify(op, a, b->value);

        if (simpler) {
            return simpler;
        }
    }
    return make(op, TYPE_WORD, a, b);
}

bool tree_is_plain(const struct node *node)
{
    return node->op == OP_NUMBER || node->op == OP_ADDRESS || node->op == OP_REAL;
}
