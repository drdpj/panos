/* What each processor does in its own way. One of x86_*.c, arm_*.c and a64_*.c supplies these. */
#ifndef TARGET_H
#define TARGET_H

#include "object.h"

extern const enum machine target_machine;
/* The distance from the frame's own address to the first parameter. */
extern const int32_t target_first_argument;
/* How many registers can keep variables, and how many work out values. Those that work things out
   have numbers from 0, and the others follow them. */
extern const uint32_t target_kept_registers;
extern const uint32_t target_work_registers;
extern const uint32_t target_real_registers;

/* Something that an instruction can use. */
enum operand_kind {
    IN_REGISTER, /* number */
    IS_NUMBER,   /* number */
    IN_FRAME,    /* at number from the frame's address */
    IN_MEMORY,   /* at the entity's address and number */
    AT_REGISTER, /* at what the register has and number */
};

struct operand {
    enum operand_kind kind;
    uint32_t reg;
    int32_t number;
    uint32_t symbol;
};

/* ---- A procedure ---- */

void target_start(uint32_t frame_size, uint32_t kept_count);
void target_return(uint32_t frame_size, uint32_t kept_count);
/* Puts the end of the stack where it is after target_start. */
void target_set_stack(uint32_t frame_size, uint32_t kept_count);
void target_finish(void); /* gives the jumps their distances */

/* ---- Words ---- */

void target_load(uint32_t to, enum type type, const struct operand *from);
void target_store(uint32_t from, enum type type, const struct operand *to);
void target_store_number(int32_t number, enum type type, const struct operand *to);
void target_address(uint32_t to, const struct operand *of);
/* "to" is one of the work registers. The ones after it can be changed. If target_is_simple, "to"
   can be any register, and only it is changed. */
bool target_is_simple(enum op op, const struct operand *with);
void target_operate(enum op op, uint32_t to, const struct operand *with);
void target_change(enum op op, uint32_t to); /* OP_NEGATE or OP_NOT */
void target_compare(uint32_t a, const struct operand *with);
void target_set(enum condition condition, uint32_t to); /* to 1 or 0, after a comparison */

/* ---- Real numbers. They have registers of their own, from 0, and are worked out in order ---- */

void target_load_real(uint32_t to, enum type type, const struct operand *from);
void target_store_real(uint32_t from, enum type type, const struct operand *to);
void target_operate_real(enum op op, uint32_t to); /* with the next register */
void target_negate_real(uint32_t to);
void target_to_real(uint32_t to, uint32_t from);
void target_to_word(uint32_t to, uint32_t from);
/* Compares two of them, the first and the next. Neither is needed after that. The conditions are
   then those without signs. */
void target_compare_real(uint32_t first);

/* ---- Jumps and calls ---- */

void target_label(int32_t label);
void target_jump(int32_t label);
void target_jump_if(enum condition condition, int32_t label);
/* Makes room for arguments on the stack. */
void target_make_room(uint32_t size);
void target_store_argument(uint32_t from, uint32_t offset);
void target_store_real_argument(uint32_t from, uint32_t offset);
/* Moves the end of the stack down by what a register has, a multiple of 16. The register is then
   the address of that end. */
void target_reserve(uint32_t reg);
/* Goes to a place in another procedure, whose frame's address is in a register. */
void target_leave(uint32_t reg, uint32_t symbol);
void target_call(uint32_t symbol);
void target_call_register(uint32_t reg);
void target_drop_room(uint32_t size);
/* The result of a call is in work register 0, or real register 0. */
void target_copy(uint32_t to, uint32_t from, uint32_t size); /* both are changed */
void target_argument_address(uint32_t to, uint32_t offset);

/* variables.c */
void target_add_local(struct procedure *procedure, struct entity *entity);

#endif
