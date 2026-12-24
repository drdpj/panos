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

/* ---- Procedures ---- */

static void begin_procedure(struct entity *entity)
{
    data_finish();
    native_keep();
    current = native_allocate(sizeof *current);
    current->entity = entity;
    build_start_labels();
    build_start_stack();
}

static void end_procedure(void)
{
    if (!current->last || current->last->kind != DO_RETURN) {
        (void)build_statement(DO_RETURN);
    }
    if (!native_failure()) {
        generate_procedure(current);
    }
    current = 0;
    data_finish();
    native_forget_procedure();
}

/* ---- Definitions ---- */

static void define(void)
{
    const struct definition definition = names_define(current);

    if (definition.has_body) {
        begin_procedure(definition.entity);
    } else if (!current) {
        native_keep();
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
    const struct node *const value = build_pop_value();

    data_fill(value, icode_short());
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
        return false;
    }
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
        } else if (!describe(instruction) && !build_place(instruction) &&
                   !build_operator(instruction) && !build_jump(instruction) &&
                   !build_call(instruction)) {
            native_fail("the I-code has an instruction that isn't known");
        }
    }
    data_finish();
    return native_failure() == 0;
}
