/* What the build_*.c files share: the stack that I-code's instructions work on. */
#ifndef BUILD_H
#define BUILD_H

#include "icode.h"
#include "names.h"

enum item_kind {
    ITEM_VALUE,     /* node works it out */
    ITEM_PLACE,     /* it is in memory, at address node */
    ITEM_PROCEDURE, /* entity, or at address node */
};

struct item {
    enum item_kind kind;
    struct node *node;
    struct shape shape;
    int32_t first;        /* the number of the first element */
    const uint32_t *bits; /* of a set, if they are all known. Then it has no node */
    struct entity *entity;
    struct argument *arguments; /* of a procedure that will be called */
    struct argument *last_argument;
    const struct parameter *parameter; /* the next one, if its type is known */
    bool is_array;
    bool is_temporary; /* a set that nothing else uses */
};

/* build_stack.c */
void build_start_stack(void);
bool build_stack_is_empty(void);
void build_push(const struct item *item);
struct item build_pop(void);
struct item *build_top(void);
void build_push_value(struct node *node);
struct node *build_value_of(const struct item *item); /* gets it from memory if need be */
struct node *build_pop_value(void);
int32_t build_pop_number(void); /* it must be a constant */

/* build.c */
struct procedure *build_procedure(void); /* null outside of any */
struct statement *build_statement(enum statement_kind kind);
struct entity *build_keep(const struct node *value); /* in a new variable */
/* The same, but it can be used until the end of the procedure. */
struct node *build_keep_long(struct node *value);
struct node *build_load(struct entity *entity); /* what is in one */

/* build_frame.c: things in the frames of other procedures */
struct node *build_address_of(struct entity *entity);
struct node *build_frame_of(const struct procedure *owner);
/* The frame that a procedure must be given when it is called, or null if it needs none. */
struct node *build_link_for(struct entity *procedure);
void build_leave(struct entity *label);

/* build_check.c: what goes wrong when the program runs, and calls of the library */
enum fault { /* lib_pascal_error.c has a message for each */
    FAULT_RANGE,
    FAULT_NIL,
    FAULT_CASE,
    FAULT_DIVISION,
    FAULT_MODULUS,
};

void build_start_faults(void);
void build_finish_faults(void); /* at the end of the procedure */
int32_t build_fault_label(enum fault fault);
/* Keeps a value, and makes sure that it is in a range. Returns what was kept. */
struct node *build_check(struct node *value, int32_t first, int32_t last);
struct node *build_check_index(struct node *value, struct node *first, struct node *last);
struct node *build_check_not_nil(struct node *value);
/* The arguments are nodes, and there are "count" of them. */
struct statement *build_library_call(const char *name, uint32_t count, struct node *const *nodes);
struct node *build_library_value(const char *name, uint32_t count, struct node *const *nodes);

/* build_set.c */
bool build_is_set(const struct item *item);
struct node *build_set_address(const struct item *item);
void build_check_set(const struct range *range); /* that is on the stack */
void build_push_set_operation(enum icode code, const struct item *a, const struct item *b);
/* Changes "left", "right" and the condition into something that can be compared as words. */
void build_compare_sets(struct node **left, struct node **right, enum condition *condition);

/* Each of these obeys an instruction if it is one of its own, and otherwise returns false. */
bool build_operator(enum icode code); /* build_operator.c */
bool build_place(enum icode code);    /* build_place.c */
bool build_jump(enum icode code);     /* build_jump.c */
bool build_call(enum icode code);     /* build_call.c */
bool build_pascal(enum icode code);   /* build_pascal.c */
bool build_set(enum icode code);      /* build_set.c */
bool build_text(enum icode code);     /* build_text.c */
bool build_loop(enum icode code);     /* build_loop.c */

/* build_text.c */
bool build_is_text(const struct item *item);
uint32_t build_text_length(const struct item *item);
struct node *build_text_order(const struct item *a, const struct item *b, uint32_t length);

/* build_loop.c */
void build_start_loops(void);
void build_finish_switches(void);
bool build_end_for(uint32_t label); /* false if there is no such loop */

/* build_jump.c */
void build_start_labels(void);
int32_t build_new_label(void);
void build_label(int32_t label);
void build_jump_to(int32_t label);
void build_jump_when(enum condition condition, struct node *a, struct node *b, int32_t label);
void build_compare_words(struct node *a, struct node *b); /* the condition comes next */
/* Nothing wants this item. If it is what the last call returned, that needn't be kept. */
void build_forget_result(const struct item *item);
void build_store(const struct item *to, const struct item *from);

#endif
