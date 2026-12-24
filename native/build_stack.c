/* The stack that I-code's instructions work on. */
#include "build.h"

enum {
    MOST_ITEMS = 256,
};

static struct item items[MOST_ITEMS];
static uint32_t count;

void build_start_stack(void)
{
    count = 0;
}

bool build_stack_is_empty(void)
{
    return count == 0;
}

void build_push(const struct item *item)
{
    if (count == MOST_ITEMS) {
        native_fail("an expression is too long");
        count = 0;
    }
    items[count] = *item;
    count++;
}

struct item *build_top(void)
{
    if (count == 0) {
        native_fail("the I-code takes something from an empty stack");
        build_push_value(tree_number(0));
    }
    return &items[count - 1];
}

struct item build_pop(void)
{
    const struct item item = *build_top();

    count--;
    return item;
}

void build_push_value(struct node *node)
{
    const struct item item = {
        .kind = ITEM_VALUE,
        .node = node,
        .shape = {.type = node->type},
    };

    build_push(&item);
}

struct node *build_value_of(const struct item *item)
{
    if (build_is_set(item)) {
        return build_set_address(item);
    }
    if (item->kind == ITEM_PLACE && item->shape.type != TYPE_RECORD && !item->is_array) {
        return tree_load(item->shape.type, item->node);
    }
    if (item->kind == ITEM_PROCEDURE && item->entity) {
        return item->entity->is_parameter ? tree_load(TYPE_WORD, item->node)
                                          : tree_address(item->entity, 0);
    }
    return item->node; /* for a record it is the address */
}

struct node *build_pop_value(void)
{
    const struct item item = build_pop();

    return build_value_of(&item);
}

int32_t build_pop_number(void)
{
    const struct node *const node = build_pop_value();

    if (node->op != OP_NUMBER) {
        native_fail("the I-code needs a constant here");
        return 0;
    }
    return node->value;
}
