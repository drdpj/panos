/* Goes through a procedure's statements, and has the target make code for each. */
#include "trees.h"

static struct procedure *current;
static uint32_t kept_count;
static int32_t exit_label;
static uint32_t whole_size;    /* of the frame */
static int32_t reserved_place; /* in it, for how much DO_RESERVE has taken */

/* ---- Statements ---- */

/* Something like i = i + 1, where i has a register, can be done right there. */
static bool store_in_place(const struct statement *statement, uint32_t home)
{
    const struct node *const value = statement->b;
    struct operand first;
    struct operand second;

    if (!value->a || !value->b || value->op == OP_COMPARE || type_is_real(value->type) ||
        type_is_real(value->a->type) || !trees_operand(value->a, &first) ||
        !trees_operand(value->b, &second) || !target_is_simple(value->op, &second) ||
        (second.kind == IN_REGISTER && second.reg == home)) {
        return false;
    }
    if (first.kind != IN_REGISTER || first.reg != home) {
        target_load(home, TYPE_WORD, &first);
    }
    target_operate(value->op, home, &second);
    return true;
}

static void store(const struct statement *statement)
{
    const struct node *const address = statement->a;
    const struct node *const value = statement->b;
    struct operand operand;

    if (type_is_real(statement->type)) {
        trees_work_out_real(value, 0, 0);
        operand = trees_place(address, 0, 1);
        target_store_real(0, statement->type, &operand);
        return;
    }
    const bool has_home = address->op == OP_ADDRESS && address->entity->home >= 0;
    if (has_home) {
        const uint32_t home = (uint32_t)address->entity->home;

        if (trees_operand(value, &operand)) {
            target_load(home, TYPE_WORD, &operand);
            return;
        }
        if (store_in_place(statement, home)) {
            return;
        }
    }
    if (value->op == OP_NUMBER) {
        operand = trees_place(address, 0, 0);
        target_store_number(value->value, statement->type, &operand);
        return;
    }
    struct operand from;
    if (statement->type == TYPE_WORD && trees_operand(value, &from) && from.kind == IN_REGISTER) {
        operand = trees_place(address, 0, 0); /* it needn't go through another register */
        target_store(from.reg, TYPE_WORD, &operand);
        return;
    }
    trees_work_out(value, 0, 0);
    operand = trees_place(address, 1, 0);
    target_store(0, statement->type, &operand);
}

static uint32_t size_of(const struct argument *argument)
{
    if (argument->size != 0) {
        return (argument->size + 3) / 4 * 4;
    }
    return type_is_real(argument->value->type) ? 8 : 4;
}

static void put_argument(const struct argument *argument, uint32_t offset)
{
    if (argument->size != 0) {
        trees_work_out(argument->value, 0, 0);
        target_argument_address(1, offset);
        target_copy(1, 0, size_of(argument));
    } else if (type_is_real(argument->value->type)) {
        trees_work_out_real(argument->value, 0, 0);
        target_store_real_argument(0, offset);
    } else {
        struct operand from;

        if (!trees_operand(argument->value, &from) || from.kind != IN_REGISTER) {
            trees_work_out(argument->value, 0, 0);
            from.reg = 0;
        }
        target_store_argument(from.reg, offset);
    }
}

static void call(const struct statement *statement)
{
    uint32_t size = 0;
    uint32_t offset = 0;

    for (const struct argument *a = statement->arguments; a; a = a->next) {
        size += size_of(a);
    }
    target_make_room(size);
    for (const struct argument *a = statement->arguments; a; a = a->next) {
        put_argument(a, offset);
        offset += size_of(a);
    }
    if (statement->entity) {
        target_call(statement->entity->symbol);
    } else {
        trees_work_out(statement->a, 0, 0);
        target_call_register(0);
    }
    target_drop_room(size);
    if (!statement->result) {
        return;
    }
    const struct node address = {.op = OP_ADDRESS, .entity = statement->result};
    const struct operand to = trees_place(&address, 1, 0);
    if (type_is_real(statement->type)) {
        target_store_real(0, TYPE_DOUBLE, &to);
    } else {
        target_store(0, TYPE_WORD, &to);
    }
}

/* Goes to a label in a procedure outside this one, whose frame's address comes first. */
static void leave(const struct statement *statement)
{
    trees_work_out(statement->a, 0, 0);
    target_leave(0, statement->entity->symbol);
}

/* Something else has used the stack since then, so its end must be put back. If there was room for
   arrays there, that must be again. */
static void land(const struct statement *statement)
{
    object_define(statement->entity->symbol, SECTION_CODE, object_code_size());
    target_set_stack(whole_size, kept_count);
    if (current->has_reserved) {
        const struct operand from = {.kind = IN_FRAME, .number = reserved_place};

        target_load(0, TYPE_WORD, &from);
        target_reserve(0);
    }
}

static void add_to_reserved(void)
{
    const struct operand total = {.kind = IN_FRAME, .number = reserved_place};
    const struct operand size = {.kind = IN_REGISTER, .reg = 0};

    target_load(1, TYPE_WORD, &total);
    target_operate(OP_ADD, 1, &size);
    target_store(1, TYPE_WORD, &total);
}

static void reserve(const struct statement *statement)
{
    const struct node address = {.op = OP_ADDRESS, .entity = statement->result};

    trees_work_out(statement->a, 0, 0);
    add_to_reserved();
    target_reserve(0);
    const struct operand to = trees_place(&address, 1, 0);
    target_store(0, TYPE_WORD, &to);
}

static void return_from(const struct statement *statement)
{
    if (statement->a && type_is_real(statement->a->type)) {
        trees_work_out_real(statement->a, 0, 0);
    } else if (statement->a) {
        trees_work_out(statement->a, 0, 0);
    }
    if (statement->next) {
        target_jump(exit_label);
    }
}

static void do_statement(const struct statement *statement)
{
    switch (statement->kind) {
    case DO_STORE:
        store(statement);
        break;
    case DO_COPY:
        trees_work_out(statement->a, 0, 0);
        trees_work_out(statement->b, 1, 0);
        target_copy(0, 1, (uint32_t)statement->value);
        break;
    case DO_CALL:
        call(statement);
        break;
    case DO_JUMP:
        target_jump(statement->value);
        break;
    case DO_JUMP_IF:
        trees_compare(statement->a, statement->b, 0, 0);
        target_jump_if(statement->condition, statement->value);
        break;
    case DO_LABEL:
        target_label(statement->value);
        break;
    case DO_RETURN:
        return_from(statement);
        break;
    case DO_LEAVE:
        leave(statement);
        break;
    case DO_LAND:
        land(statement);
        break;
    case DO_RESERVE:
        reserve(statement);
        break;
    }
}

/* ---- A procedure ---- */

/* Parameters that are kept in registers come from the frame. */
static void load_parameters(void)
{
    for (const struct entity *e = current->locals; e; e = e->next_local) {
        if (e->home >= 0 && e->offset >= target_first_argument) {
            const struct operand from = {.kind = IN_FRAME, .number = e->offset};

            target_load((uint32_t)e->home, TYPE_WORD, &from);
        }
    }
}

void generate_procedure(struct procedure *procedure)
{
    /* The size of the frame isn't known until the end, so there is room for the most that the
       registers can need. */
    enum {
        MOST_PLACES = 32,
    };

    current = procedure;
    kept_count = variables_choose(procedure, target_work_registers,
                                  procedure->can_be_resumed ? 0 : target_kept_registers);
    if (procedure->can_be_resumed) {
        kept_count = target_kept_registers; /* its caller may have used them */
    }
    if (procedure->has_reserved) {
        procedure->frame_size += 4;
        reserved_place = -(int32_t)procedure->frame_size;
    }
    trees_frame_size = procedure->frame_size;
    whole_size = (trees_frame_size + (MOST_PLACES * 4) + 15) / 16 * 16;
    procedure->label_count++;
    exit_label = procedure->label_count;

    while (object_code_size() % 16 != 0) {
        object_add_code(0);
    }
    object_define(procedure->entity->symbol, SECTION_CODE, object_code_size());
    target_start(whole_size, kept_count);
    load_parameters();
    if (procedure->has_reserved) {
        const struct operand total = {.kind = IN_FRAME, .number = reserved_place};

        target_store_number(0, TYPE_WORD, &total);
    }
    for (const struct statement *s = procedure->first; s; s = s->next) {
        do_statement(s);
    }
    if (trees_frame_size > whole_size) {
        native_fail("a procedure is too complicated");
    }
    target_label(exit_label);
    if (procedure->has_reserved) {
        target_set_stack(whole_size, kept_count);
    }
    target_return(whole_size, kept_count);
    target_finish();
}
