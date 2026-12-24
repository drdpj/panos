/* I-code's instructions for Pascal's texts, which are arrays of characters. */
#include "build.h"

/* An array in Pascal is a record with one field. A text in the program itself is some data. */
bool build_is_text(const struct item *item)
{
    return names_is_pascal() && item->kind == ITEM_PLACE &&
           (item->shape.type == TYPE_RECORD || (item->entity && item->entity->length > 1));
}

uint32_t build_text_length(const struct item *item)
{
    const struct format *const format = item->shape.format;

    if (item->shape.type != TYPE_RECORD) {
        return item->entity->length;
    }
    return format && format->field_count == 1 ? format->fields[0].count : 0;
}

struct node *build_text_order(const struct item *a, const struct item *b, uint32_t length)
{
    struct node *const nodes[] = {a->node, b->node, tree_number((int32_t)length)};

    return build_library_value("native order", 3, nodes);
}

/* The lengths of both are given. The front end only lets texts through that have the same. */
static uint32_t pop_length(void)
{
    const int32_t b = build_pop_number();
    const int32_t a = build_pop_number();

    if (a != b) {
        native_fail("two texts have different lengths");
    }
    return (uint32_t)a;
}

static void compare_texts(void)
{
    const uint32_t length = pop_length();
    const struct item b = build_pop();
    const struct item a = build_pop();

    build_compare_words(build_text_order(&a, &b, length), tree_number(0));
}

static void copy_text(void)
{
    const uint32_t length = pop_length();
    struct node *const from = build_pop_value();
    struct node *const to = build_pop_value();
    struct statement *const statement = build_statement(DO_COPY);

    statement->a = to;
    statement->b = from;
    statement->value = (int32_t)length;
}

bool build_text(enum icode code)
{
    switch (code) {
    case ICODE_COMPARE_TEXTS:
        compare_texts();
        return true;
    case ICODE_COPY_TEXT:
        copy_text();
        return true;
    default:
        return false;
    }
}
