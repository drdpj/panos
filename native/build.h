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
    bool is_array;
    int32_t first; /* the number of the first element */
    struct entity *entity;
    struct argument *arguments; /* of a procedure that will be called */
    struct argument *last_argument;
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

/* Each of these obeys an instruction if it is one of its own, and otherwise returns false. */
bool build_operator(enum icode code); /* build_operator.c */
bool build_place(enum icode code);    /* build_place.c */
bool build_jump(enum icode code);     /* build_jump.c */
bool build_call(enum icode code);     /* build_call.c */
void build_start_labels(void);
/* Nothing wants this item. If it is what the last call returned, that needn't be kept. */
void build_forget_result(const struct item *item);
void build_store(const struct item *to, const struct item *from);

#endif
