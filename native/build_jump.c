/* I-code's instructions for jumps, labels and comparisons. A label has a number that can be used
   again: a jump forward goes to the next label with that number, and a jump back to the last. */
#include "build.h"

enum {
    MOST_LABELS = 4096,
};

static int32_t ahead[MOST_LABELS]; /* our own number for the next one, or 0 if nothing wants it */
static int32_t behind[MOST_LABELS];

/* What is compared, until the condition comes. */
static struct node *left;
static struct node *right;
static bool is_unsigned;

void build_start_labels(void)
{
    for (uint32_t i = 0; i < MOST_LABELS; i++) {
        ahead[i] = 0;
        behind[i] = 0;
    }
}

static int32_t new_label(void)
{
    struct procedure *const procedure = build_procedure();

    procedure->label_count++;
    return procedure->label_count;
}

static uint32_t read_label(void)
{
    const uint32_t label = icode_short();

    if (label >= MOST_LABELS) {
        native_fail("a procedure has too many labels");
        return 0;
    }
    return label;
}

static int32_t read_label_ahead(void)
{
    const uint32_t label = read_label();

    if (ahead[label] == 0) {
        ahead[label] = new_label();
    }
    return ahead[label];
}

static void place_label(void)
{
    const uint32_t label = read_label();

    behind[label] = ahead[label] != 0 ? ahead[label] : new_label();
    ahead[label] = 0;
    build_statement(DO_LABEL)->value = behind[label];
}

/* A label in the program itself. Its entity keeps our number for it. */
static int32_t read_user_label(void)
{
    struct entity *const entity = names_find(icode_short());

    if (entity->offset == 0) {
        entity->offset = new_label();
    }
    return entity->offset;
}

/* ---- Conditions ---- */

static bool condition_of(uint32_t code, enum condition *condition)
{
    switch (code) {
    case ICODE_IF_EQUAL:
        *condition = IF_EQUAL;
        return true;
    case ICODE_IF_NOT_EQUAL:
        *condition = IF_NOT_EQUAL;
        return true;
    case ICODE_IF_LESS:
        *condition = is_unsigned ? IF_BELOW : IF_LESS;
        return true;
    case ICODE_IF_NOT_LESS:
        *condition = is_unsigned ? IF_NOT_BELOW : IF_NOT_LESS;
        return true;
    case ICODE_IF_GREATER:
        *condition = is_unsigned ? IF_ABOVE : IF_GREATER;
        return true;
    case ICODE_IF_NOT_GREATER:
        *condition = is_unsigned ? IF_NOT_ABOVE : IF_NOT_GREATER;
        return true;
    default:
        return false;
    }
}

/* If one side is real, both are, and then the conditions are always those without signs. */
static void compare(bool without_signs)
{
    right = build_pop_value();
    left = build_pop_value();
    is_unsigned = without_signs;
    if (type_is_real(left->type) || type_is_real(right->type)) {
        left = tree_to_real(left);
        right = tree_to_real(right);
        is_unsigned = true;
    }
}

static void jump_if(enum condition condition)
{
    struct statement *const statement = build_statement(DO_JUMP_IF);

    statement->a = left;
    statement->b = right;
    statement->condition = condition;
    statement->value = read_label_ahead();
}

static void compare_value(bool without_signs)
{
    enum condition condition = IF_EQUAL;

    compare(without_signs);
    if (!condition_of(icode_byte(), &condition)) {
        native_fail("the I-code has a condition that isn't known");
    }
    struct node *const node = tree_binary(OP_COMPARE, left, right);
    node->type = TYPE_WORD;
    node->value = (int32_t)condition;
    build_push_value(node);
}

static void jump_if_zero(enum condition condition)
{
    build_push_value(tree_number(0));
    compare(false);
    jump_if(condition);
}

static bool jump(enum icode code)
{
    switch (code) {
    case ICODE_LABEL:
        place_label();
        return true;
    case ICODE_FORWARD:
        build_statement(DO_JUMP)->value = read_label_ahead();
        return true;
    case ICODE_BACK:
        build_statement(DO_JUMP)->value = behind[read_label()];
        return true;
    case ICODE_JUMP:
        build_statement(DO_JUMP)->value = read_user_label();
        return true;
    case ICODE_USER_LABEL:
        build_statement(DO_LABEL)->value = read_user_label();
        return true;
    default:
        return false;
    }
}

bool build_jump(enum icode code)
{
    enum condition condition = IF_EQUAL;

    if (condition_of(code, &condition)) {
        jump_if(condition);
        return true;
    }
    switch (code) {
    case ICODE_COMPARE:
    case ICODE_COMPARE_UNSIGNED:
        compare(code == ICODE_COMPARE_UNSIGNED);
        return true;
    case ICODE_COMPARE_VALUE:
    case ICODE_COMPARE_VALUE_UNSIGNED:
        compare_value(code == ICODE_COMPARE_VALUE_UNSIGNED);
        return true;
    case ICODE_IF_ZERO:
    case ICODE_IF_NOT_ZERO:
        jump_if_zero(code == ICODE_IF_ZERO ? IF_EQUAL : IF_NOT_EQUAL);
        return true;
    default:
        return jump(code);
    }
}
