/* What a file of I-code defines: variables, procedures, labels, and the formats of records. */
#include "names.h"
#include "icode.h"
#include "object.h"
#include "target.h"

enum {
    MOST_TAGS = 8192,
    MOST_FIELDS = 1024,
    WORD = 4,
};

/* The parts of a definition. */
enum {
    KIND_WORD = 1,
    KIND_REAL = 2,
    KIND_RECORD = 4,
    FORM_SIMPLE = 1,
    FORM_REFERENCE = 2,
    FORM_LABEL = 3,
    FORM_FORMAT = 4,
    FORM_ROUTINE = 7,
    FORM_FUNCTION = 8,
    FORM_ARRAY = 11,
    SIZE_BYTE = 2,
    SIZE_SHORT = 3,
    SIZE_LONG = 4,
    PLACE_MASK = 7, /* 0 is the frame, 1 is for this file only, and 3 is for others too */
    ONLY_HERE = 1,
    NOT_HERE = 8,
};

static struct entity *entities[MOST_TAGS];
static struct format *formats[MOST_TAGS];

/* Where the next definitions go. */
static enum {
    IN_FILE,
    IN_RECORD,
    IN_PARAMETERS,
} where;
static struct format *open_format;
static struct field fields[MOST_FIELDS];
static struct entity *last;
static bool has_bounds;
static int32_t first_bound;
static int32_t last_bound;

void names_start(void)
{
    for (uint32_t i = 0; i < MOST_TAGS; i++) {
        entities[i] = 0;
        formats[i] = 0;
    }
    where = IN_FILE;
    open_format = 0;
    has_bounds = false;
}

struct entity *names_new_entity(enum place place)
{
    struct entity *const entity = native_allocate(sizeof *entity);

    entity->place = place;
    entity->home = -1;
    return entity;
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

/* ---- Records ---- */

/* Gives the last field its place, now that its size is known. */
static void place_field(uint32_t count)
{
    struct field *const field = &fields[open_format->field_count - 1];

    field->offset = names_align(open_format->size, &field->shape);
    open_format->size = field->offset + (field->shape.size * count);
}

static void define_field(const struct shape *shape, bool is_array)
{
    if (open_format->field_count == MOST_FIELDS) {
        native_fail("a record has too many fields");
        return;
    }
    fields[open_format->field_count] = (struct field){.shape = *shape, .is_array = is_array};
    open_format->field_count++;
    if (!is_array) {
        place_field(1);
    }
}

void names_open(void)
{
    where = open_format ? IN_RECORD : IN_PARAMETERS;
}

void names_close(void)
{
    if (where == IN_RECORD) {
        const struct shape word = {.size = WORD};

        open_format->size = names_align(open_format->size, &word);
        open_format->fields = native_allocate(sizeof(struct field) * open_format->field_count);
        for (uint32_t i = 0; i < open_format->field_count; i++) {
            open_format->fields[i] = fields[i];
        }
        open_format = 0;
    }
    where = IN_FILE;
}

bool names_are_open(void)
{
    return where != IN_FILE;
}

/* ---- Variables in the frame ---- */

/* The frame grows down, and the parameters are above it. */
static void place_local(struct procedure *procedure, struct entity *entity, uint32_t size)
{
    entity->place = PLACE_FRAME;
    if (where == IN_PARAMETERS) {
        entity->offset = target_first_argument + (int32_t)procedure->argument_size;
        procedure->argument_size += (size + WORD - 1) / WORD * WORD;
    } else {
        procedure->frame_size += (size + WORD - 1) / WORD * WORD;
        entity->offset = -(int32_t)procedure->frame_size;
    }
    target_add_local(procedure, entity);
}

struct entity *names_new_local(struct procedure *procedure, enum type type)
{
    struct entity *const entity = names_new_entity(PLACE_FRAME);

    entity->shape = names_shape(type);
    entity->is_brief = true;
    place_local(procedure, entity, entity->shape.size);
    return entity;
}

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
        fields[open_format->field_count - 1].first = first;
        place_field(count);
    } else if (owner && last && last->is_array) {
        last->first = first;
        place_local(owner, last, last->shape.size * count);
    } else {
        native_fail("the I-code has bounds for no array");
    }
}

/* ---- Definitions ---- */

static struct shape read_shape(uint32_t kind, uint32_t size)
{
    struct shape shape = {.type = TYPE_WORD};

    if (kind == KIND_REAL) {
        shape.type = size == SIZE_LONG ? TYPE_DOUBLE : TYPE_FLOAT;
    } else if (kind == KIND_RECORD) {
        shape.type = TYPE_RECORD;
        shape.format = names_format(size);
    } else if (size == SIZE_BYTE) {
        shape.type = TYPE_BYTE;
    } else if (size == SIZE_SHORT) {
        shape.type = TYPE_SHORT;
    }
    shape.size = names_size_of(&shape);
    return shape;
}

struct words {
    uint32_t tag;
    struct icode_text name;
    uint32_t kind;
    uint32_t form;
    uint32_t size;
    uint32_t flags;
};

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

static void define_procedure(struct entity *entity, const struct words *words,
                             struct definition *definition)
{
    entity->is_procedure = true;
    entity->place = PLACE_CODE;
    if (words->form == FORM_ROUTINE) {
        entity->shape = (struct shape){0};
    }
    entity->symbol = object_symbol(words->name.bytes, words->name.length);
    definition->has_body = (words->flags & NOT_HERE) == 0;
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
        place_local(procedure, entity, entity->is_reference ? WORD : entity->shape.size);
    }
}

struct definition names_define(struct procedure *procedure)
{
    struct definition definition = {0};
    const struct words words = read_definition();

    owner = procedure;
    if (words.form == FORM_FORMAT) {
        definition.is_format = true;
        open_format = native_allocate(sizeof *open_format);
        formats[words.tag] = open_format;
        return definition;
    }
    const struct shape shape = read_shape(words.kind, words.size);
    if (where == IN_RECORD) {
        define_field(&shape, words.form == FORM_ARRAY);
        return definition;
    }
    struct entity *const entity = names_new_entity(PLACE_NOWHERE);
    entity->shape = shape;
    entities[words.tag] = entity;
    last = entity;
    definition.entity = entity;
    if (words.form == FORM_LABEL) {
        entity->is_label = true;
    } else if (words.form == FORM_FUNCTION || words.form == FORM_ROUTINE) {
        define_procedure(entity, &words, &definition);
    } else {
        define_variable(entity, &words, procedure, &definition);
    }
    return definition;
}
