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

static void negate(enum op op)
{
    struct node *const a = build_pop_value();

    build_push_value(tree_unary(op, type_is_real(a->type) ? TYPE_DOUBLE : TYPE_WORD, a));
}

bool build_operator(enum icode code)
{
    enum op op = OP_ADD;

    if (operation_of(code, &op)) {
        struct node *const b = build_pop_value();
        struct node *const a = build_pop_value();

        build_push_value(code == ICODE_DIVIDE_REAL
                             ? tree_binary(op, tree_to_real(a), tree_to_real(b))
                             : tree_binary(op, a, b));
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
        build_push_value(tree_to_word(build_pop_value()));
        return true;
    default:
        return false;
    }
}
