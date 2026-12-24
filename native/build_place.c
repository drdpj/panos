/* I-code's instructions that put things on the stack, and find places in memory. */
#include "build.h"

/* ---- Names and constants ---- */

static void push_entity(struct entity *entity)
{
    struct item item = {
        .kind = entity->is_procedure ? ITEM_PROCEDURE : ITEM_PLACE,
        .node = build_address_of(entity),
        .shape = entity->shape,
        .is_array = entity->is_array,
        .first = entity->first,
        .entity = entity,
        .parameter = entity->parameters,
    };

    if (entity->is_reference) {
        item.node = tree_load(TYPE_WORD, item.node);
    }
    build_push(&item);
}

static void push_text(void)
{
    const struct icode_text text = icode_text();
    struct entity *const entity = data_text(text.bytes, text.length);

    entity->is_array = true; /* so that its value is its address */
    push_entity(entity);
}

/* The digits can end with an @, and then there is a power of 10 with 16 bits. The length before
   them can't be used for that, as Pascal's front end gives that of the number in the program. */
static void push_real(void)
{
    uint32_t left = icode_short();
    const struct icode_text start = icode_digits(0);
    uint32_t length = 0;
    int32_t exponent = 0;

    for (; left != 0; left--) {
        if (icode_byte() == '@') {
            exponent = (int16_t)icode_short();
            break;
        }
        length++;
    }
    build_push_value(data_real(start.bytes, length, exponent));
}

/* The size of a type. A record's is 0, and then its format. */
static void push_size(void)
{
    const enum type type = names_type(icode_byte());
    const uint32_t size =
        type == TYPE_NONE ? names_format(icode_short())->size : names_shape(type).size;

    build_push_value(tree_number((int32_t)size));
}

/* ---- Places ---- */

/* An array's place is that of its first element. This is where the one with number 0 would be. */
static struct node *place_of_zero(const struct item *item)
{
    return item->is_array ? tree_binary(OP_SUBTRACT, item->node,
                                        tree_number(item->first * (int32_t)item->shape.size))
                          : item->node;
}

/* Moves a place on by some elements. */
static void add_elements(struct item *item, struct node *count)
{
    struct node *const distance =
        tree_binary(OP_MULTIPLY, count, tree_number((int32_t)item->shape.size));

    item->node = tree_binary(OP_ADD, item->node, distance);
    item->kind = ITEM_PLACE;
}

static void find_element(bool from_first)
{
    struct node *count = build_pop_value();
    struct item *const item = build_top();

    if (from_first && item->first != 0) {
        count = tree_binary(OP_SUBTRACT, count, tree_number(item->first));
    }
    add_elements(item, count);
    item->is_array = false;
    item->entity = 0;
}

static void find_field(void)
{
    const uint32_t number = icode_short();
    struct item *const item = build_top();
    const struct format *const format = item->shape.format;

    if (!format || number == 0 || number > format->field_count) {
        native_fail("the I-code uses a field that isn't there");
        return;
    }
    const struct field *const field = &format->fields[number - 1];
    item->node = tree_binary(OP_ADD, place_of_zero(item), tree_number((int32_t)field->offset));
    item->shape = field->shape;
    item->is_array = field->is_array;
    item->first = field->first;
    item->entity = 0;
}

static void follow_pointer(void)
{
    const struct item item = {
        .kind = ITEM_PLACE,
        .node = build_pop_value(),
        .shape = names_shape(names_type(icode_short())),
    };

    build_push(&item);
}

static void set_format(void)
{
    struct item *const item = build_top();

    item->shape.format = names_format(icode_short());
    item->shape.size = item->shape.format->size;
}

static void take_address(void)
{
    const struct item item = build_pop();

    build_push_value(item.kind == ITEM_PROCEDURE ? build_value_of(&item) : place_of_zero(&item));
}

/* ---- The order of the stack ---- */

static void swap(void)
{
    const struct item b = build_pop();
    const struct item a = build_pop();

    build_push(&b);
    build_push(&a);
}

/* What the item is now, which later changes must not affect. */
static void take_value(void)
{
    struct node *const value = build_pop_value();

    if (tree_is_plain(value)) {
        build_push_value(value);
    } else {
        push_entity(build_keep(value));
    }
}

static void fix_place(void)
{
    struct item *const item = build_top();

    if (item->kind == ITEM_PLACE && !tree_is_plain(item->node)) {
        item->node = tree_load(TYPE_WORD, tree_address(build_keep(item->node), 0));
    }
}

static bool order_stack(enum icode code)
{
    struct item item;

    switch (code) {
    case ICODE_COPY:
        item = *build_top();
        build_push(&item);
        return true;
    case ICODE_DROP:
        item = build_pop();
        build_forget_result(&item);
        return true;
    case ICODE_SWAP:
        swap();
        return true;
    case ICODE_VALUE:
        take_value();
        return true;
    case ICODE_FIX_PLACE:
        fix_place();
        return true;
    default:
        return false;
    }
}

bool build_place(enum icode code)
{
    switch (code) {
    case ICODE_NAME:
        push_entity(names_find(icode_short()));
        return true;
    case ICODE_NUMBER:
        build_push_value(tree_number(icode_word()));
        return true;
    case ICODE_TEXT:
        push_text();
        return true;
    case ICODE_REAL:
        push_real();
        return true;
    case ICODE_SIZE:
        push_size();
        return true;
    case ICODE_ELEMENT:
    case ICODE_ADD_TO_ADDRESS:
        find_element(code == ICODE_ELEMENT);
        return true;
    case ICODE_FIELD:
        find_field();
        return true;
    case ICODE_FOLLOW:
        follow_pointer();
        return true;
    case ICODE_FORMAT:
    case ICODE_RECORD_FORMAT:
        set_format();
        return true;
    case ICODE_ADDRESS:
        take_address();
        return true;
    default:
        return order_stack(code);
    }
}
