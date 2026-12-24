/* What the names_*.c files share. */
#ifndef NAMES_PRIVATE_H
#define NAMES_PRIVATE_H

#include "names.h"

enum {
    MOST_TAGS = 8192,
    WORD = 4,
};

/* The parts of a definition. */
enum {
    KIND_WORD = 1,
    KIND_REAL = 2,
    KIND_TEXT = 3,
    KIND_RECORD = 4,
    KIND_BOOLEAN = 5,
    KIND_SET = 6,
    KIND_ENUMERATION = 7,
    KIND_POINTER = 9, /* or a file */
    KIND_CHARACTER = 10,
    FORM_SIMPLE = 1,
    FORM_REFERENCE = 2,
    FORM_LABEL = 3,
    FORM_FORMAT = 4,
    FORM_SWITCH = 6,
    FORM_ROUTINE = 7,
    FORM_FUNCTION = 8,
    FORM_ARRAY = 11,
    SIZE_BYTE = 2,
    SIZE_SHORT = 3,
    SIZE_LONG = 4,
    PLACE_MASK = 7, /* 0 is the frame, 1 is for this file only, and 3 is for others too */
    ONLY_HERE = 1,
    FOR_OTHERS = 3,
    NOT_HERE = 8,
    BY_ADDRESS = 0x10, /* Pascal's var */
};

struct words {
    uint32_t tag;
    struct icode_text name;
    uint32_t kind;
    uint32_t form;
    uint32_t size;
    uint32_t flags;
};

/* names_record.c */
void record_start(void);
void record_begin(struct format *format);
bool record_is_open(void);
void record_add_field(const struct shape *shape, bool is_array);
void record_set_dimension(int32_t first, uint32_t count);
void record_finish(void);

/* names_procedure.c */
void procedure_start_names(void);
/* "old" is what had the tag before, or null. Returns that, if this says more about the same. */
struct entity *procedure_define(struct entity *old, struct entity *entity,
                                const struct words *words, struct procedure *owner,
                                struct definition *definition);
/* The parameters that come next belong to the last procedure that was defined. */
void procedure_add_parameter(const struct words *words, const struct shape *shape);
bool procedure_has_body(void);

/* names.c */
void names_place_local(struct procedure *procedure, struct entity *entity, uint32_t size,
                       bool is_parameter);

#endif
