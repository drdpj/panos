/* What can go wrong when a Pascal program runs, and calls of the library. The code for a fault is
   at the end of the procedure, so that the usual way has no jumps. */
#include "build.h"
#include "object.h"

/* The places that go to one fault. */
struct place_of_fault {
    enum fault fault;
    uint32_t line;
    int32_t label;
    struct place_of_fault *next;
};

static struct place_of_fault *faults;

void build_start_faults(void)
{
    faults = 0;
}

int32_t build_fault_label(enum fault fault)
{
    const uint32_t line = icode_line();

    for (const struct place_of_fault *f = faults; f; f = f->next) {
        if (f->fault == fault && f->line == line) {
            return f->label;
        }
    }
    struct place_of_fault *const place = native_allocate(sizeof *place);
    *place = (struct place_of_fault){fault, line, build_new_label(), faults};
    faults = place;
    return place->label;
}

/* The library's procedure never comes back. */
void build_finish_faults(void)
{
    const struct icode_text name = build_procedure()->entity->name;

    for (const struct place_of_fault *f = faults; f; f = f->next) {
        struct node *const nodes[] = {
            tree_number((int32_t)f->fault),
            tree_number((int32_t)f->line),
            tree_address(data_text(name.bytes, name.length), 0),
        };

        build_label(f->label);
        (void)build_library_call("native fault", 3, nodes);
    }
    if (faults) {
        (void)build_statement(DO_RETURN);
    }
    faults = 0;
}

/* ---- Checks ---- */

struct node *build_check(struct node *value, int32_t first, int32_t last)
{
    if (value->op == OP_NUMBER && value->value >= first && value->value <= last) {
        return value;
    }
    return build_check_index(value, tree_number(first), tree_number(last));
}

/* Without signs, one comparison sees to both ends. */
struct node *build_check_index(struct node *value, struct node *first, struct node *last)
{
    struct node *const kept = build_load(build_keep(value));

    build_jump_when(IF_ABOVE, tree_binary(OP_SUBTRACT, kept, first),
                    tree_binary(OP_SUBTRACT, last, first), build_fault_label(FAULT_RANGE));
    return kept;
}

struct node *build_check_not_nil(struct node *value)
{
    struct node *const kept = build_load(build_keep(value));

    build_jump_when(IF_EQUAL, kept, tree_number(0), build_fault_label(FAULT_NIL));
    return kept;
}

/* ---- The library ---- */

struct statement *build_library_call(const char *name, uint32_t count, struct node *const *nodes)
{
    struct entity *const entity = names_new_entity(PLACE_EXTERNAL);
    struct argument **next = 0;
    uint32_t length = 0;

    while (name[length]) {
        length++;
    }
    entity->symbol = object_symbol((const uint8_t *)name, length);
    struct statement *const statement = build_statement(DO_CALL);
    statement->entity = entity;
    next = &statement->arguments;
    for (uint32_t i = 0; i < count; i++) {
        *next = native_allocate(sizeof **next);
        (*next)->value = nodes[i];
        next = &(*next)->next;
    }
    return statement;
}

struct node *build_library_value(const char *name, uint32_t count, struct node *const *nodes)
{
    struct entity *const result = names_new_local(build_procedure(), TYPE_WORD);
    struct statement *const statement = build_library_call(name, count, nodes);

    statement->type = TYPE_WORD;
    statement->result = result;
    return build_load(result);
}
