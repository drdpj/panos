/* The formats of records: which fields they have, and where. */
#include "icode.h"
#include "names_private.h"

enum {
    MOST_FIELDS = 1024,
    MOST_NESTED = 32,
};

static struct format *open_format;
static struct field fields[MOST_FIELDS];

/* The variants of a Pascal record begin at the same place, and what follows them comes after the
   largest. There can be others inside one. */
static struct {
    uint32_t start;
    uint32_t largest;
} variants[MOST_NESTED];

static uint32_t variant_depth;

void record_start(void)
{
    open_format = 0;
}

void record_begin(struct format *format)
{
    open_format = format;
    variant_depth = 0;
}

bool record_is_open(void)
{
    return open_format != 0;
}

/* Gives the last field its place, now that its size is known. */
static void place_field(uint32_t count)
{
    struct field *const field = &fields[open_format->field_count - 1];

    field->count = count;
    field->offset = names_align(open_format->size, &field->shape);
    open_format->size = field->offset + (field->shape.size * count);
}

void record_add_field(const struct shape *shape, bool is_array)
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

void record_set_dimension(int32_t first, uint32_t count)
{
    fields[open_format->field_count - 1].first = first;
    place_field(count);
}

/* ---- Variants ---- */

static void begin_variants(void)
{
    if (variant_depth == MOST_NESTED) {
        native_fail("a record has too many variants inside each other");
        return;
    }
    variants[variant_depth].start = open_format->size;
    variants[variant_depth].largest = open_format->size;
    variant_depth++;
}

static void end_variant(void)
{
    if (variant_depth == 0) {
        native_fail("the I-code ends a variant that hasn't begun");
        return;
    }
    if (open_format->size > variants[variant_depth - 1].largest) {
        variants[variant_depth - 1].largest = open_format->size;
    }
    open_format->size = variants[variant_depth - 1].start;
}

bool names_vary(uint32_t code)
{
    if (code != ICODE_VARIANTS && code != ICODE_NEXT_VARIANT && code != ICODE_END_VARIANTS) {
        return false;
    }
    if (!open_format) {
        native_fail("the I-code has variants outside of a record");
    } else if (code == ICODE_VARIANTS) {
        begin_variants();
    } else {
        end_variant();
        if (code == ICODE_END_VARIANTS && variant_depth != 0) {
            variant_depth--;
            open_format->size = variants[variant_depth].largest;
        }
    }
    return true;
}

/* ---- The end ---- */

void record_finish(void)
{
    const struct shape word = {.size = WORD};

    open_format->size = names_align(open_format->size, &word);
    open_format->fields = native_allocate(sizeof(struct field) * open_format->field_count);
    for (uint32_t i = 0; i < open_format->field_count; i++) {
        open_format->fields[i] = fields[i];
    }
    open_format = 0;
}
