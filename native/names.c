/* What a file of I-code defines: variables, labels and the others. The formats of records are in
   names_record.c, and more about procedures in names_procedure.c. */
#include "icode.h"
#include "names_private.h"
#include "object.h"

static struct entity *entities[MOST_TAGS];
static struct format *formats[MOST_TAGS];
static struct range ranges[MOST_TAGS];

/* Where the next definitions go. */
static enum {
    IN_FILE,
    IN_RECORD,
    IN_PARAMETERS,
} where;
static struct entity *last;
static bool has_bounds;
static int32_t first_bound;
static int32_t last_bound;
static bool is_pascal;

void names_start(void)
{
    for (uint32_t i = 0; i < MOST_TAGS; i++) {
        entities[i] = 0;
        formats[i] = 0;
    }
    where = IN_FILE;
    has_bounds = false;
    is_pascal = false;
    record_start();
    procedure_start_names();
}

void names_set_pascal(void)
{
    is_pascal = true;
}

bool names_is_pascal(void)
{
    return is_pascal;
}

void names_forget_others(void)
{
    for (uint32_t i = 0; i < MOST_TAGS; i++) {
        if (!native_is_kept(entities[i])) {
            entities[i] = 0;
        }
        if (!native_is_kept(formats[i])) {
            formats[i] = 0;
        }
    }
}

struct entity *names_find(uint32_t tag)
{
    if (tag >= MOST_TAGS || !entities[tag]) {
        native_fail("the I-code uses something that isn't defined");
        return names_new_entity(PLACE_NOWHERE);
    }
    return entities[tag];
}

struct format *names_format(uint32_t tag)
{
    if (tag >= MOST_TAGS || !formats[tag]) {
        native_fail("the I-code uses a record that isn't defined");
        return native_allocate(sizeof(struct format));
    }
    return formats[tag];
}

void names_open(void)
{
    where = record_is_open() ? IN_RECORD : IN_PARAMETERS;
}

void names_close(void)
{
    if (where == IN_RECORD) {
        record_finish();
    }
    where = IN_FILE;
}

bool names_are_open(void)
{
    return where != IN_FILE;
}

/* ---- Ranges ---- */

void names_set_range(uint32_t tag, int32_t first, int32_t last_one)
{
    if (tag >= MOST_TAGS) {
        native_fail("the program defines too much");
        return;
    }
    ranges[tag] = (struct range){first, last_one};
}

struct range names_range(uint32_t tag)
{
    return tag < MOST_TAGS ? ranges[tag] : (struct range){0};
}

/* ---- Arrays ---- */

void names_set_bounds(int32_t first, int32_t last_one)
{
    has_bounds = true;
    first_bound = first;
    last_bound = last_one;
}

static struct procedure *owner;

void names_set_dimension(int32_t first, int32_t last_one)
{
    const uint32_t count = (uint32_t)(last_one - first) + 1;

    if (where == IN_RECORD) {
        record_set_dimension(first, count);
    } else if (owner && last && last->is_array) {
        last->first = first;
        names_place_local(owner, last, last->shape.size * count, false);
    } else {
        native_fail("the I-code has bounds for no array");
    }
}

/* ---- Definitions ---- */

/* The type of a whole number, by its size. A pointer has the size of what it points to. */
static enum type type_of_word(uint32_t kind, uint32_t size)
{
    if (kind == KIND_TEXT || kind == KIND_BOOLEAN || kind == KIND_ENUMERATION ||
        kind == KIND_CHARACTER || (kind == KIND_WORD && size == SIZE_BYTE)) {
        return TYPE_BYTE;
    }
    return kind == KIND_WORD && size == SIZE_SHORT ? TYPE_SHORT : TYPE_WORD;
}

static struct shape read_shape(uint32_t kind, uint32_t size)
{
    struct shape shape = {0};

    if (kind == KIND_REAL) {
        shape.type = size == SIZE_LONG ? TYPE_DOUBLE : TYPE_FLOAT;
    } else if (kind == KIND_RECORD) {
        shape.type = TYPE_RECORD;
        shape.format = names_format(size);
    } else if (kind == KIND_SET) {
        shape.type = TYPE_SET;
    } else {
        shape.type = type_of_word(kind, size);
    }
    shape.size = names_size_of(&shape);
    return shape;
}

static struct words read_definition(void)
{
    struct words words;

    words.tag = icode_short();
    words.name = icode_name();
    const uint32_t both = icode_short();
    words.kind = both >> 4 & 15;
    words.form = both & 15;
    words.size = icode_short();
    words.flags = icode_short();
    if (words.tag >= MOST_TAGS) {
        native_fail("the program defines too much");
        words.tag = 0;
    }
    return words;
}

static uint32_t find_symbol(const struct words *words)
{
    const bool is_shared = (words->flags & PLACE_MASK) != ONLY_HERE;

    return object_symbol(words->name.bytes, is_shared ? words->name.length : 0);
}

/* Pascal's main program keeps its records where the procedures inside it can find them. */
static void define_local(struct procedure *procedure, struct entity *entity,
                         struct definition *definition, const struct words *words)
{
    const enum type type = entity->shape.type;

    if (procedure->is_program && (type == TYPE_RECORD || type == TYPE_SET)) {
        entity->owner = procedure;
        names_move_to_data(entity);
        return;
    }
    entity->is_in_range = is_pascal;
    names_place_local(procedure, entity, entity->is_reference ? WORD : entity->shape.size,
                      where == IN_PARAMETERS);
    definition->begins_as_zero = words->kind == KIND_POINTER && where != IN_PARAMETERS;
}

static void define_variable(struct entity *entity, const struct words *words,
                            struct procedure *procedure, struct definition *definition)
{
    entity->is_array = words->form == FORM_ARRAY;
    entity->is_reference = words->form == FORM_REFERENCE;
    if ((words->flags & PLACE_MASK) != 0) {
        entity->place = PLACE_DATA;
        entity->symbol = find_symbol(words);
        definition->has_data = (words->flags & NOT_HERE) == 0;
        entity->first = has_bounds ? first_bound : 0;
        if (definition->has_data) {
            const uint32_t count =
                entity->is_array && has_bounds ? (uint32_t)(last_bound - first_bound) + 1 : 1;

            data_begin(entity, entity->shape.size * count);
        }
        has_bounds = false;
    } else if (procedure && !entity->is_array) {
        define_local(procedure, entity, definition, words);
    } else if (is_pascal && where == IN_FILE) {
        names_move_to_data(entity); /* a module's variable */
    }
}

/* A procedure, or one that is a parameter of another. */
static void define_procedure(struct entity *entity, const struct words *words,
                             struct procedure *procedure, struct definition *definition)
{
    if (where != IN_PARAMETERS) {
        definition->entity =
            procedure_define(entities[words->tag], entity, words, procedure, definition);
        return;
    }
    entity->is_procedure = true;
    entity->is_parameter = true;
    entity->is_forward = true; /* its own parameters come later */
    if (words->form == FORM_ROUTINE) {
        entity->shape = (struct shape){0};
    }
    names_place_local(procedure, entity, 2 * WORD, true);
}

static void define_switch(struct entity *entity)
{
    entity->is_label = true;
    entity->first = first_bound;
    entity->length = (uint32_t)(last_bound - first_bound) + 1;
    has_bounds = false;
}

/* What isn't a format or a field. */
static void define_name(struct entity *entity, const struct words *words,
                        struct procedure *procedure, struct definition *definition)
{
    definition->entity = entity;
    if (words->form == FORM_LABEL) {
        entity->is_label = true;
        entity->owner = procedure;
    } else if (words->form == FORM_SWITCH) {
        define_switch(entity);
    } else if (words->form == FORM_FUNCTION || words->form == FORM_ROUTINE) {
        define_procedure(entity, words, procedure, definition);
    } else {
        define_variable(entity, words, procedure, definition);
    }
}

struct definition names_define(struct procedure *procedure)
{
    struct definition definition = {0};
    const struct words words = read_definition();

    owner = procedure;
    if (words.form == FORM_FORMAT) {
        definition.is_format = true;
        formats[words.tag] = native_allocate(sizeof(struct format));
        record_begin(formats[words.tag]);
        return definition;
    }
    struct shape shape = read_shape(words.kind, words.size);
    if (where == IN_RECORD) {
        record_add_field(&shape, words.form == FORM_ARRAY);
        return definition;
    }
    if (is_pascal && (words.flags & BY_ADDRESS) != 0) {
        shape = names_shape(TYPE_WORD);
    }
    struct entity *const entity = names_new_entity(PLACE_NOWHERE);
    entity->shape = shape;
    if (is_pascal && where == IN_PARAMETERS) {
        procedure_add_parameter(&words, &shape);
        if (!procedure_has_body()) {
            return definition; /* only the types of its parameters matter now */
        }
    }
    define_name(entity, &words, procedure, &definition);
    entities[words.tag] = definition.entity;
    last = entity;
    return definition;
}
