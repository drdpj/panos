/* What a file of I-code defines. */
#ifndef NAMES_H
#define NAMES_H

#include "native.h"

/* The definition that is read last. */
struct definition {
    struct entity *entity;
    bool is_format;
    bool has_body; /* it is a procedure, and its code follows */
    bool has_data; /* it is a variable that isn't in the frame, and it is here */
};

void names_start(void);
struct entity *names_find(uint32_t tag);
struct format *names_format(uint32_t tag);
/* Reads what follows ICODE_DEFINE. Names go in the procedure, or in a record, or in the file. */
struct definition names_define(struct procedure *procedure);
/* ICODE_START and ICODE_FINISH come round the fields of a record, or a procedure's parameters. */
void names_open(void);
void names_close(void);
bool names_are_open(void);
/* The bounds of an array: of the next that is defined, or of the last that was. */
void names_set_bounds(int32_t first, int32_t last);
void names_set_dimension(int32_t first, int32_t last);

struct entity *names_new_entity(enum place place);
struct entity *names_new_local(struct procedure *procedure, enum type type);
uint32_t names_size_of(const struct shape *shape);
struct shape names_shape(enum type type);
/* Moves an offset on to where something of this shape can be. */
uint32_t names_align(uint32_t offset, const struct shape *shape);

/* data.c: the memory for variables that aren't in the frame. */
void data_start(void);
void data_begin(struct entity *entity, uint32_t size);
void data_set_type(enum type type);
void data_fill(const struct node *value, uint32_t count);
void data_finish(void);
struct entity *data_text(const uint8_t *bytes, uint32_t length);
struct node *data_real(const uint8_t *digits, uint32_t length, int32_t exponent);

#endif
