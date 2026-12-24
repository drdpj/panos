/* What a file of I-code defines. */
#ifndef NAMES_H
#define NAMES_H

#include "icode.h"
#include "native.h"

/* The definition that is read last. */
struct definition {
    struct entity *entity;
    bool is_format;
    bool has_body;       /* it is a procedure, and its code follows */
    bool has_data;       /* it is a variable that isn't in the frame, and it is here */
    bool begins_as_zero; /* it may be a file, and must be 0 until that is open */
};

void names_start(void);
void names_set_pascal(void); /* the I-code is Pascal's */
bool names_is_pascal(void);
/* Forgets those whose memory was given back. */
void names_forget_others(void);
struct entity *names_find(uint32_t tag);
struct format *names_format(uint32_t tag);
/* Reads what follows ICODE_DEFINE. Names go in the procedure, or in a record, or in the file. */
struct definition names_define(struct procedure *procedure);
/* ICODE_START and ICODE_FINISH come round the fields of a record, or a procedure's parameters. */
void names_open(void);
void names_close(void);
bool names_are_open(void);
/* Obeys the instructions that say which fields of a record have the same place. For others it
   returns false. */
bool names_vary(uint32_t code);
/* The next procedure has this name in other files. */
void names_set_external(struct icode_text name);
struct icode_text names_take_external(void); /* or an empty one */
/* The bounds of an array: of the next that is defined, or of the last that was. */
void names_set_bounds(int32_t first, int32_t last);
void names_set_dimension(int32_t first, int32_t last);

struct entity *names_new_entity(enum place place);
struct entity *names_new_local(struct procedure *procedure, enum type type);
/* One more parameter, after the others. */
struct entity *names_new_parameter(struct procedure *procedure);
/* Gives a variable a place that is always the same, and not in the frame. */
void names_move_to_data(struct entity *entity);

/* What a variable of some type can have in it. */
struct range {
    int32_t first;
    int32_t last;
};

void names_set_range(uint32_t tag, int32_t first, int32_t last);
struct range names_range(uint32_t tag);
/* What I-code's number for a type means here. */
enum type names_type(uint32_t code);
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
struct entity *data_bits(const uint32_t *words, uint32_t count);
struct entity *data_text(const uint8_t *bytes, uint32_t length);
struct node *data_real(const uint8_t *digits, uint32_t length, int32_t exponent);

#endif
