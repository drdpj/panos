/* Working out trees. A tree has others in it, so these procedures call each other. They go no
   deeper than the program's expressions do. */
#include "trees.h"

/* NOLINTBEGIN(misc-no-recursion) */

uint32_t trees_frame_size;

/* A new place in the frame, for what the registers have no room for. */
static struct operand new_place(void)
{
    trees_frame_size += 4;
    return (struct operand){.kind = IN_FRAME, .number = -(int32_t)trees_frame_size};
}

/* ---- Operands ---- */

static struct operand operand_of_entity(const struct entity *entity, int32_t more)
{
    if (entity->place == PLACE_FRAME) {
        return (struct operand){.kind = IN_FRAME, .number = entity->offset + more};
    }
    return (struct operand){.kind = IN_MEMORY, .symbol = entity->symbol, .number = more};
}

/* A number, or a word that can be used where it is. */
bool trees_operand(const struct node *node, struct operand *operand)
{
    if (node->op == OP_NUMBER) {
        *operand = (struct operand){.kind = IS_NUMBER, .number = node->value};
        return true;
    }
    if (node->op != OP_LOAD || node->a->op != OP_ADDRESS) {
        return false;
    }
    if (node->a->entity->home >= 0) {
        *operand = (struct operand){.kind = IN_REGISTER, .reg = (uint32_t)node->a->entity->home};
        return true;
    }
    if (node->type != TYPE_WORD) {
        return false;
    }
    *operand = operand_of_entity(node->a->entity, node->a->value);
    return true;
}

/* Finds what is at an address, perhaps with register "to". */
struct operand trees_place(const struct node *address, uint32_t to, uint32_t real)
{
    struct operand operand;
    int32_t more = 0;

    if (address->op == OP_ADDRESS) {
        const struct entity *const entity = address->entity;

        if (entity->home >= 0) {
            return (struct operand){.kind = IN_REGISTER, .reg = (uint32_t)entity->home};
        }
        return operand_of_entity(entity, address->value);
    }
    if (address->op == OP_ADD && address->b->op == OP_NUMBER) {
        more = address->b->value;
        address = address->a;
    }
    if (trees_operand(address, &operand) && operand.kind == IN_REGISTER) {
        return (struct operand){.kind = AT_REGISTER, .reg = operand.reg, .number = more};
    }
    trees_work_out(address, to, real);
    return (struct operand){.kind = AT_REGISTER, .reg = to, .number = more};
}

/* ---- Words ---- */

/* Works out the second side of an operation, after the first is in "to". If there is no register
   for it, that must be done before the first, and then this returns false. */
static bool find_second(const struct node *b, uint32_t to, uint32_t real, struct operand *operand)
{
    if (trees_operand(b, operand)) {
        return true;
    }
    if (to + 1 == target_work_registers) {
        return false;
    }
    trees_work_out(b, to + 1, real);
    *operand = (struct operand){.kind = IN_REGISTER, .reg = to + 1};
    return true;
}

/* Both sides of an operation: the first in "to". */
static struct operand work_out_both(const struct node *a, const struct node *b, uint32_t to,
                                    uint32_t real)
{
    struct operand second;

    if (!trees_operand(b, &second) && to + 1 == target_work_registers) {
        const struct operand place = new_place();

        trees_work_out(b, to, real);
        target_store(to, TYPE_WORD, &place);
        trees_work_out(a, to, real);
        return place;
    }
    trees_work_out(a, to, real);
    (void)find_second(b, to, real, &second);
    return second;
}

void trees_compare(const struct node *a, const struct node *b, uint32_t to, uint32_t real)
{
    struct operand first;

    if (type_is_real(a->type)) {
        trees_work_out_real(a, to, real);
        trees_work_out_real(b, to, real + 1);
        target_compare_real(real);
        return;
    }
    struct operand second;
    if (trees_operand(a, &first) && first.kind == IN_REGISTER && trees_operand(b, &second)) {
        target_compare(first.reg, &second);
        return;
    }
    second = work_out_both(a, b, to, real);
    target_compare(to, &second);
}

void trees_work_out(const struct node *node, uint32_t to, uint32_t real)
{
    struct operand operand;

    if (trees_operand(node, &operand)) {
        target_load(to, TYPE_WORD, &operand);
        return;
    }
    switch (node->op) {
    case OP_ADDRESS:
        operand = operand_of_entity(node->entity, node->value);
        target_address(to, &operand);
        break;
    case OP_LOAD:
        operand = trees_place(node->a, to, real);
        target_load(to, node->type, &operand);
        break;
    case OP_NEGATE:
    case OP_NOT:
        trees_work_out(node->a, to, real);
        target_change(node->op, to);
        break;
    case OP_COMPARE:
        trees_compare(node->a, node->b, to, real);
        target_set((enum condition)node->value, to);
        break;
    case OP_TO_WORD:
        trees_work_out_real(node->a, to, real);
        target_to_word(to, real);
        break;
    default:
        operand = work_out_both(node->a, node->b, to, real);
        target_operate(node->op, to, &operand);
        break;
    }
}

/* ---- Real numbers ---- */

void trees_work_out_real(const struct node *node, uint32_t to, uint32_t real)
{
    struct operand operand;

    if (real == target_real_registers) {
        native_fail("an expression with real numbers is too long");
        return;
    }
    switch (node->op) {
    case OP_LOAD:
        operand = trees_place(node->a, to, real);
        target_load_real(real, node->type, &operand);
        break;
    case OP_TO_REAL:
        trees_work_out(node->a, to, real);
        target_to_real(real, to);
        break;
    case OP_NEGATE:
        trees_work_out_real(node->a, to, real);
        target_negate_real(real);
        break;
    default:
        trees_work_out_real(node->a, to, real);
        trees_work_out_real(node->b, to, real + 1);
        target_operate_real(node->op, real);
        break;
    }
}

/* NOLINTEND(misc-no-recursion) */
