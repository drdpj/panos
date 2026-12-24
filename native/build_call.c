/* I-code's instructions for storing things, and for calling procedures and returning from them. */
#include "build.h"
#include "object.h"

/* ---- Storing ---- */

static void copy_record(struct node *to, struct node *from, uint32_t size)
{
    struct statement *const statement = build_statement(DO_COPY);

    statement->a = to;
    statement->b = from;
    statement->value = (int32_t)size;
}

void build_store(const struct item *to, const struct item *from)
{
    if (to->kind != ITEM_PLACE) {
        native_fail("the I-code stores something in no place");
        return;
    }
    if (to->shape.type == TYPE_RECORD) {
        copy_record(to->node, from->node, to->shape.size);
        return;
    }
    struct node *const value = build_value_of(from);
    struct statement *const statement = build_statement(DO_STORE);
    statement->type = to->shape.type;
    statement->a = to->node;
    statement->b = type_is_real(to->shape.type) ? tree_to_real(value) : tree_to_word(value);
}

static void store(void)
{
    const struct item from = build_pop();
    const struct item to = build_pop();

    build_store(&to, &from);
}

/* ---- Calling ---- */

static void add_argument(void)
{
    const struct item item = build_pop();
    struct item *const procedure = build_top();
    struct argument *const argument = native_allocate(sizeof *argument);

    if (item.kind == ITEM_PLACE && item.shape.type == TYPE_RECORD && !item.is_array) {
        argument->value = item.node;
        argument->size = item.shape.size;
    } else {
        argument->value = build_value_of(&item);
    }
    if (procedure->last_argument) {
        procedure->last_argument->next = argument;
    } else {
        procedure->arguments = argument;
    }
    procedure->last_argument = argument;
}

/* A record that is returned is at the address in the result, but not for long. */
static void push_record_result(struct statement *statement, const struct shape *shape)
{
    struct entity *const address = names_new_local(build_procedure(), TYPE_WORD);
    struct item item = {
        .kind = ITEM_PLACE,
        .node = tree_load(TYPE_WORD, tree_address(address, 0)),
        .shape = *shape,
    };

    statement->type = TYPE_WORD;
    statement->result = address;
    build_push(&item);
}

static void call(bool has_value)
{
    const struct item procedure = build_pop();
    struct statement *const statement = build_statement(DO_CALL);
    const enum type type = procedure.shape.type;

    statement->arguments = procedure.arguments;
    statement->entity = procedure.entity;
    statement->a = procedure.node;
    if (procedure.entity && object_symbol_is(procedure.entity->symbol, "setjmp")) {
        build_procedure()->can_be_resumed = true;
    }
    if (procedure.kind != ITEM_PROCEDURE) {
        native_fail("the I-code calls something that isn't a procedure");
    }
    if (!has_value) {
        return;
    }
    if (type == TYPE_RECORD) {
        push_record_result(statement, &procedure.shape);
        return;
    }
    statement->type = type_is_real(type) ? TYPE_DOUBLE : TYPE_WORD;
    statement->result = names_new_local(build_procedure(), statement->type);
    const struct item item = {
        .kind = ITEM_PLACE,
        .node = tree_address(statement->result, 0),
        .shape = names_shape(statement->type),
    };
    build_push(&item);
}

void build_forget_result(const struct item *item)
{
    struct statement *const last = build_procedure()->last;

    if (last && last->kind == DO_CALL && last->result && item->kind == ITEM_PLACE &&
        item->node->op == OP_ADDRESS && item->node->entity == last->result) {
        last->result = 0;
    }
}

/* Makes a pointer into a procedure that has some type of result. */
static void make_procedure(void)
{
    struct item *const item = build_top();
    struct node *const address = build_value_of(item);

    *item = (struct item){
        .kind = ITEM_PROCEDURE,
        .node = address,
        .shape = names_shape((enum type)icode_short()),
    };
}

/* ---- Returning ---- */

/* A record is copied to a place of its own, as the frame will soon be gone. */
static void return_record(struct statement *statement, const struct item *item)
{
    struct entity *const place = names_new_entity(PLACE_DATA);

    place->symbol = object_symbol(0, 0);
    object_define(place->symbol, SECTION_ZERO, object_reserve_zeros(item->shape.size));
    copy_record(tree_address(place, 0), item->node, item->shape.size);
    statement->a = tree_address(place, 0);
}

static void return_value(void)
{
    const struct item item = build_pop();
    const struct shape *const shape = &build_procedure()->entity->shape;
    struct statement value = {0};

    if (shape->type == TYPE_RECORD) {
        return_record(&value, &item);
    } else if (type_is_real(shape->type)) {
        value.a = tree_to_real(build_value_of(&item));
    } else {
        value.a = tree_to_word(build_value_of(&item));
    }
    if (shape->type == TYPE_BYTE) {
        value.a = tree_binary(OP_AND, value.a, tree_number(0xFF));
    }
    build_statement(DO_RETURN)->a = value.a;
}

bool build_call(enum icode code)
{
    switch (code) {
    case ICODE_STORE:
        store();
        return true;
    case ICODE_ARGUMENT:
        add_argument();
        return true;
    case ICODE_CALL:
    case ICODE_CALL_VALUE:
        call(code == ICODE_CALL_VALUE);
        return true;
    case ICODE_PROCEDURE:
        make_procedure();
        return true;
    case ICODE_RESULT:
        return_value();
        return true;
    case ICODE_RETURN:
        (void)build_statement(DO_RETURN);
        return true;
    default:
        return false;
    }
}
