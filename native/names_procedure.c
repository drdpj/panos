/* What a file of I-code says about procedures and their parameters. */
#include "icode.h"
#include "names_private.h"
#include "object.h"

/* Pascal says what the runtime library's names are before it defines a procedure of that. */
static struct icode_text external_name;

/* The procedure whose parameters come next. */
static struct entity *described;
static struct parameter *last_parameter;
static bool has_body;

void procedure_start_names(void)
{
    external_name.length = 0;
    described = 0;
    has_body = false;
}

void names_set_external(struct icode_text name)
{
    external_name = name;
}

struct icode_text names_take_external(void)
{
    const struct icode_text name = external_name;

    external_name.length = 0;
    return name;
}

bool procedure_has_body(void)
{
    return has_body;
}

/* Two of Pascal's procedures can have the same name, if they are inside others. So only those that
   are for other files, or from them, keep theirs. */
static uint32_t symbol_of(const struct words *words)
{
    struct icode_text name = names_take_external();

    if (name.length == 0 && (!names_is_pascal() || (words->flags & PLACE_MASK) == FOR_OTHERS)) {
        name = words->name;
    }
    return object_symbol(name.bytes, name.length);
}

static struct entity *describe(struct entity *entity)
{
    described = entity;
    entity->parameters = 0;
    last_parameter = 0;
    return entity;
}

struct entity *procedure_define(struct entity *old, struct entity *entity,
                                const struct words *words, struct procedure *owner,
                                struct definition *definition)
{
    const bool is_forward = names_is_pascal() && words->flags == NOT_HERE;

    has_body = (words->flags & NOT_HERE) == 0;
    if (old && old->is_procedure && old->is_forward) {
        /* The parameters of one that was a parameter, or the body of one that was promised. */
        old->is_forward = false;
        definition->has_body = has_body;
        return describe(old);
    }
    entity->is_procedure = true;
    entity->is_forward = is_forward;
    entity->place = PLACE_CODE;
    entity->owner = owner;
    entity->name = words->name;
    if (words->form == FORM_ROUTINE) {
        entity->shape = (struct shape){0};
    }
    entity->symbol = symbol_of(words);
    definition->has_body = has_body;
    return describe(entity);
}

static bool is_called(struct icode_text name, const char *other)
{
    for (uint32_t i = 0; i < name.length; i++) {
        if (name.bytes[i] != (uint8_t)other[i]) { /* this stops at the other's end too */
            return false;
        }
    }
    return other[name.length] == 0;
}

/* These are Panos's own, which need the address of a text. They can't know its size. */
static bool wants_addresses(const struct entity *procedure)
{
    return names_is_pascal() && !has_body &&
           (is_called(procedure->name, "FINDINPUT") || is_called(procedure->name, "FINDOUTPUT"));
}

void procedure_add_parameter(const struct words *words, const struct shape *shape)
{
    struct parameter *const parameter = native_allocate(sizeof *parameter);

    if (!described) {
        return;
    }
    parameter->shape = *shape;
    parameter->is_reference =
        words->form == FORM_REFERENCE || (shape->type == TYPE_RECORD && wants_addresses(described));
    parameter->is_procedure = words->form == FORM_ROUTINE || words->form == FORM_FUNCTION;
    if (last_parameter) {
        last_parameter->next = parameter;
    } else {
        described->parameters = parameter;
    }
    last_parameter = parameter;
}
