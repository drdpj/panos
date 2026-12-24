/* The memory for variables that aren't in the frame, and what is in it at the start. */
#include "names.h"
#include "object.h"
#include "real.h"

/* A constant waits until the variable before it is complete, as it can be in the middle of one. */
struct constant {
    const uint8_t *bytes;
    uint32_t length;
    bool has_length; /* a byte with it comes first */
    uint64_t real;
    uint32_t symbol;
    struct constant *next;
};

static struct constant *first_constant;

/* The variable that is being filled. */
static struct entity *entity;
static uint32_t start;
static uint32_t total;
static bool is_filled;
static enum type fill_type;

void data_start(void)
{
    first_constant = 0;
    entity = 0;
}

/* ---- Constants ---- */

static struct entity *add_constant(struct constant *constant)
{
    struct entity *const result = names_new_entity(PLACE_DATA);

    constant->symbol = object_symbol(0, 0);
    constant->next = first_constant;
    first_constant = constant;
    result->symbol = constant->symbol;
    return result;
}

/* A text has its length before it, and may have a zero at its end. */
struct entity *data_text(const uint8_t *bytes, uint32_t length)
{
    struct constant *const constant = native_allocate(sizeof *constant);
    struct entity *const result = add_constant(constant);

    constant->bytes = bytes;
    constant->length = length;
    constant->has_length = true;
    result->shape = names_shape(TYPE_BYTE);
    return result;
}

/* Some words. They must stay where they are until the procedure ends. */
struct entity *data_bits(const uint32_t *words, uint32_t count)
{
    struct constant *const constant = native_allocate(sizeof *constant);

    constant->bytes = (const uint8_t *)words;
    constant->length = count * 4;
    return add_constant(constant);
}

struct node *data_real(const uint8_t *digits, uint32_t length, int32_t exponent)
{
    struct constant *const constant = native_allocate(sizeof *constant);
    struct entity *const result = add_constant(constant);

    constant->real = real_from_digits(digits, length, exponent);
    result->shape = names_shape(TYPE_DOUBLE);
    struct node *const node = tree_load(TYPE_DOUBLE, tree_address(result, 0));
    node->entity = result; /* data_fill needs it */
    return node;
}

static uint64_t real_of(const struct entity *of)
{
    for (const struct constant *c = first_constant; c; c = c->next) {
        if (c->symbol == of->symbol) {
            return c->real;
        }
    }
    return 0;
}

static void put_constants(void)
{
    for (const struct constant *c = first_constant; c; c = c->next) {
        object_align_data(c->bytes ? 4 : 8);
        object_define(c->symbol, SECTION_DATA, object_data_size());
        if (c->bytes) {
            if (c->has_length) {
                object_add_data(c->length, 1);
            }
            for (uint32_t i = 0; i < c->length; i++) {
                object_add_data(c->bytes[i], 1);
            }
        } else {
            object_add_data((uint32_t)c->real, 4);
            object_add_data((uint32_t)(c->real >> 32), 4);
        }
    }
    first_constant = 0;
}

/* ---- Variables ---- */

void data_begin(struct entity *new_entity, uint32_t size)
{
    data_finish();
    object_align_data(8);
    entity = new_entity;
    start = object_data_size();
    total = size;
    is_filled = false;
    fill_type = entity->shape.type;
    object_define(entity->symbol, SECTION_DATA, start);
}

void data_set_type(enum type type)
{
    fill_type = type;
}

/* The bits of a constant, which can have a minus before it. */
static uint64_t bits_of(const struct node *value)
{
    uint64_t sign = 0;

    for (; value->op == OP_NEGATE; value = value->a) {
        sign ^= (uint64_t)1 << 63;
    }
    return (value->entity ? real_of(value->entity) : real_from_word(value->value)) ^ sign;
}

static void put_value(const struct node *value, enum type type)
{
    const struct shape shape = names_shape(type);

    object_align_data(shape.size < 4 ? shape.size : 4);
    if (type_is_real(type)) {
        const uint64_t bits = bits_of(value);

        if (type == TYPE_FLOAT) {
            object_add_data(real_to_float(bits), 4);
        } else {
            object_add_data((uint32_t)bits, 4);
            object_add_data((uint32_t)(bits >> 32), 4);
        }
        return;
    }
    if (value->op == OP_ADDRESS) {
        object_add_change(SECTION_DATA, object_data_size(), value->entity->symbol, CHANGE_WORD);
    } else if (value->op != OP_NUMBER) {
        native_fail("a variable begins with something that isn't a constant");
    }
    object_add_data((uint32_t)value->value, shape.size);
}

void data_fill(const struct node *value, uint32_t count)
{
    if (!entity) {
        native_fail("the I-code has a value for no variable");
        return;
    }
    const uint32_t size =
        fill_type == TYPE_RECORD ? entity->shape.size : names_shape(fill_type).size;
    entity->length += count * size;

    /* A large variable that is all 0 needn't be in the file. */
    if (!is_filled && value->op == OP_NUMBER && value->value == 0 && count * size >= total) {
        object_define(entity->symbol, SECTION_ZERO, object_reserve_zeros(count * size));
        entity = 0;
        return;
    }
    is_filled = true;
    for (uint32_t i = 0; i < count; i++) {
        if (fill_type == TYPE_RECORD) {
            object_align_data(4);
            object_add_data(0, size);
        } else {
            put_value(value, fill_type);
        }
    }
}

/* Makes the variable as large as it should be. */
void data_finish(void)
{
    if (entity) {
        const uint32_t size = object_data_size() - start;

        if (size < total) {
            object_add_data(0, total - size);
        }
        entity = 0;
    }
    put_constants();
}
