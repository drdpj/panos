/* Reads a whole file of I-code, and compiles each procedure as soon as it is complete. */
#include "build.h"
#include "object.h"

static struct procedure *current;

struct procedure *build_procedure(void)
{
    static struct procedure nowhere;

    if (!current) {
        native_fail("the I-code has code outside of any procedure");
        return &nowhere;
    }
    return current;
}

struct statement *build_statement(enum statement_kind kind)
{
    struct statement *const statement = native_allocate(sizeof *statement);
    struct procedure *const procedure = build_procedure();

    statement->kind = kind;
    if (procedure->last) {
        procedure->last->next = statement;
    } else {
        procedure->first = statement;
    }
    procedure->last = statement;
    return statement;
}

struct entity *build_keep(const struct node *value)
{
    const enum type type = type_is_real(value->type) ? TYPE_DOUBLE : TYPE_WORD;
    struct entity *const entity = names_new_local(build_procedure(), type);
    struct statement *const statement = build_statement(DO_STORE);

    statement->type = type;
    statement->a = tree_address(entity, 0);
    statement->b = (struct node *)(uintptr_t)value;
    return entity;
}

struct node *build_load(struct entity *entity)
{
    return tree_load(entity->shape.type, tree_address(entity, 0));
}

struct node *build_keep_long(struct node *value)
{
    if (tree_is_plain(value)) {
        return value;
    }
    struct entity *const entity = build_keep(value);
    entity->is_brief = false;
    return build_load(entity);
}

/* ---- Procedures ---- */

/* These belong to the procedure whose code is being read. Pascal's procedures can have others
   inside, but those come before the code of the one outside. */
static void start_code(void)
{
    build_start_labels();
    build_start_stack();
    build_start_faults();
    build_start_loops();
}

static void begin_procedure(struct entity *entity)
{
    const uint32_t memory_used = native_memory_used();
    struct procedure *const outside = current;

    data_finish();
    current = native_allocate(sizeof *current);
    current->memory_used = memory_used;
    current->outside = outside;
    current->entity = entity;
    current->frame = names_new_entity(PLACE_FRAME);
    start_code();
}

/* The main program is a procedure here, with the name that C's has. */
static void begin_program(void)
{
    static const uint8_t name[] = {'m', 'a', 'i', 'n'};
    struct entity *const entity = names_new_entity(PLACE_CODE);

    entity->is_procedure = true;
    entity->symbol = object_symbol(name, sizeof name);
    entity->name = names_take_external(); /* that is only for messages */
    begin_procedure(entity);
    current->is_program = true;
    current->main_frame = names_new_entity(PLACE_NOWHERE);
    current->main_frame->shape = names_shape(TYPE_WORD);
}

/* A procedure that is inside another, and not only in the main program, is given its frame. The
   types of the parameters are kept for its callers. */
static void end_parameters(void)
{
    if (!names_is_pascal() || !current || current->has_parameters) {
        return;
    }
    current->has_parameters = true;
    if (current->entity->owner && !current->entity->owner->is_program) {
        current->link = names_new_parameter(current);
    }
    current->memory_used = native_memory_used();
}

/* Others go to a label in the main program with this. */
static void keep_main_frame(void)
{
    struct statement *const statement = native_allocate(sizeof *statement);

    statement->kind = DO_STORE;
    statement->type = TYPE_WORD;
    statement->a = tree_address(current->main_frame, 0);
    statement->b = tree_address(current->frame, 0);
    statement->next = current->first;
    current->first = statement;
}

static void end_procedure(void)
{
    struct procedure *const outside = current->outside;
    const uint32_t memory_used = current->memory_used;

    if (!current->last || current->last->kind != DO_RETURN) {
        (void)build_statement(DO_RETURN);
    }
    build_finish_switches();
    build_finish_faults();
    if (current->main_frame && current->main_frame->place != PLACE_NOWHERE) {
        keep_main_frame();
    }
    if (!native_failure()) {
        generate_procedure(current);
    }
    current = outside;
    data_finish();
    native_forget(memory_used);
    names_forget_others();
    start_code();
}

/* ---- Definitions ---- */

static void define(void)
{
    const struct definition definition = names_define(current);

    if (definition.has_body) {
        begin_procedure(definition.entity);
    }
    if (definition.begins_as_zero) {
        struct statement *const statement = build_statement(DO_STORE);

        statement->type = TYPE_WORD;
        statement->a = tree_address(definition.entity, 0);
        statement->b = tree_number(0);
    }
}

static void set_bounds(bool is_dimension)
{
    const int32_t last = build_pop_number();
    const int32_t first = build_pop_number();

    if (is_dimension) {
        (void)
            icode_short(); /* how many dimensions, and how many arrays. It is always one of each */
        (void)icode_short();
        names_set_dimension(first, last);
    } else {
        names_set_bounds(first, last);
    }
}

static void fill(void)
{
    /* Pascal's static variables can begin without a value. */
    const struct node *const value = build_stack_is_empty() ? tree_number(0) : build_pop_value();

    data_fill(value, icode_short());
}

static void define_range(void)
{
    const int32_t last = build_pop_number();
    const int32_t first = build_pop_number();

    names_set_range(icode_short(), first, last);
}

/* Those that only Pascal has. */
static bool describe_pascal(enum icode code)
{
    switch (code) {
    case ICODE_CONTROL:
        (void)icode_short();
        names_set_pascal();
        return true;
    case ICODE_EXTERNAL_NAME:
        names_set_external(icode_text());
        return true;
    case ICODE_PROGRAM:
        begin_program();
        return true;
    case ICODE_RANGE:
        define_range();
        return true;
    default:
        return names_vary(code);
    }
}

/* The instructions that aren't code. */
static bool describe(enum icode code)
{
    switch (code) {
    case ICODE_NEW_LINE:
        return true;
    case ICODE_LANGUAGE:
        (void)icode_short();
        return true;
    case ICODE_LINE:
        icode_set_line(icode_short());
        return true;
    case ICODE_DEFINE:
        define();
        return true;
    case ICODE_START:
        names_open();
        return true;
    case ICODE_FINISH:
        names_close();
        end_parameters();
        return true;
    case ICODE_BOUNDS:
    case ICODE_DIMENSION:
        set_bounds(code == ICODE_DIMENSION);
        return true;
    case ICODE_FILL:
        fill();
        return true;
    case ICODE_ELEMENTS:
        data_set_type((enum type)icode_short());
        return true;
    default:
        return describe_pascal(code);
    }
}

static bool obey(enum icode code)
{
    return describe(code) || build_place(code) || build_operator(code) || build_jump(code) ||
           build_call(code) || build_pascal(code) || build_set(code) || build_text(code) ||
           build_loop(code);
}

bool native_compile(const uint8_t *code, uint32_t size)
{
    native_start_memory();
    object_start();
    icode_start(code, size);
    names_start();
    data_start();
    build_start_stack();
    current = 0;
    while (icode_has_more() && !native_failure()) {
        const enum icode instruction = icode_next();

        if (instruction == ICODE_END) {
            if (!current) {
                break;
            }
            end_procedure();
        } else if (!obey(instruction)) {
            native_fail("the I-code has an instruction that isn't known");
        }
    }
    data_finish();
    return native_failure() == 0;
}
