/* I-code's instructions for arithmetic. */
#include "build.h"

static bool operation_of(enum icode code, enum op *op)
{
    static const struct {
        enum icode code;
        enum op op;
    } operations[] = {
        {ICODE_ADD, OP_ADD},
        {ICODE_SUBTRACT, OP_SUBTRACT},
        {ICODE_MULTIPLY, OP_MULTIPLY},
        {ICODE_DIVIDE, OP_DIVIDE},
        {ICODE_DIVIDE_REAL, OP_DIVIDE},
        {ICODE_REMAINDER, OP_REMAINDER},
        {ICODE_DIVIDE_UNSIGNED, OP_DIVIDE_UNSIGNED},
        {ICODE_REMAINDER_UNSIGNED, OP_REMAINDER_UNSIGNED},
        {ICODE_AND, OP_AND},
        {ICODE_OR, OP_OR},
        {ICODE_XOR, OP_XOR},
        {ICODE_SHIFT_LEFT, OP_SHIFT_LEFT},
        {ICODE_SHIFT_RIGHT, OP_SHIFT_RIGHT},
    };

    for (uint32_t i = 0; i < sizeof operations / sizeof *operations; i++) {
        if (operations[i].code == code) {
            *op = operations[i].op;
            return true;
        }
    }
    return false;
}

/* The processors do different things after a division by 0, and Pascal's programs must stop. */
static struct node *check_divisor(struct node *divisor)
{
    if (!names_is_pascal() || (divisor->op == OP_NUMBER && divisor->value != 0)) {
        return divisor;
    }
    divisor = build_load(build_keep(divisor));
    build_jump_when(IF_EQUAL, divisor, tree_number(0), build_fault_label(FAULT_DIVISION));
    return divisor;
}

static void operate(enum icode code, enum op op)
{
    const struct item b = build_pop();
    const struct item a = build_pop();

    if (build_is_set(&a) || build_is_set(&b)) {
        build_push_set_operation(code, &a, &b);
        return;
    }
    struct node *const left = build_value_of(&a);
    struct node *right = build_value_of(&b);
    if (code == ICODE_DIVIDE && !type_is_real(left->type) && !type_is_real(right->type)) {
        right = check_divisor(right);
    }
    build_push_value(code == ICODE_DIVIDE_REAL
                         ? tree_binary(op, tree_to_real(left), tree_to_real(right))
                         : tree_binary(op, left, right));
}

static void negate(enum op op)
{
    struct node *const a = build_pop_value();

    build_push_value(tree_unary(op, type_is_real(a->type) ? TYPE_DOUBLE : TYPE_WORD, a));
}

bool build_operator(enum icode code)
{
    enum op op = OP_ADD;

    if (operation_of(code, &op)) {
        operate(code, op);
        return true;
    }
    switch (code) {
    case ICODE_NEGATE:
        negate(OP_NEGATE);
        return true;
    case ICODE_NOT:
        negate(OP_NOT);
        return true;
    case ICODE_TO_REAL:
        build_push_value(tree_to_real(build_pop_value()));
        return true;
    case ICODE_TO_WORD:
        if (names_is_pascal()) {
            return false; /* build_pascal.c checks the size too */
        }
        build_push_value(tree_to_word(build_pop_value()));
        return true;
    default:
        return false;
    }
}
