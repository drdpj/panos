/* Native code from Acorn's own compilers. This isn't part of Acorn's Panos.

   Acorn's C and Pascal compilers each have a front end, which writes a file of I-code. Acorn's back
   end, LLbe, makes 32016 code from that. The back end here makes code for the processor that Panos
   itself is running on. docs/native.md describes I-code and how this works.

   The order of the work:
     icode.c                   reads the instructions of I-code
     names*.c, data.c          what is defined, and the memory for it
     build.c, build_*.c        makes a list of statements for each procedure, with trees in them
     variables.c               chooses which variables are kept in registers
     generate.c                goes through the statements, and has the target make the code
     x86_*.c, arm_*.c, a64_*.c the targets
     object.c                  the file that is made. link.c joins some, and load.c runs one

   All memory for this is in fixed arrays. A program that is too large for them gets a message. */
#ifndef NATIVE_H
#define NATIVE_H

#include <stdbool.h>
#include <stdint.h>

/* ---- Types ---- */

/* What a place in memory holds. The numbers are those of I-code's pointers. */
enum type {
    TYPE_NONE = 0,
    TYPE_WORD = 1,
    TYPE_SHORT = 2, /* 16 bits, with a sign */
    TYPE_BYTE = 3,  /* without one */
    TYPE_FLOAT = 5, /* 32 bits */
    TYPE_DOUBLE = 6,
    TYPE_SET = 7, /* of 256 bits. This number is ours */
    TYPE_RECORD = 8,
};

static inline bool type_is_real(enum type type)
{
    return type == TYPE_FLOAT || type == TYPE_DOUBLE;
}

/* ---- What a name stands for ---- */

/* A text in the I-code itself. */
struct icode_text {
    const uint8_t *bytes;
    uint32_t length;
};

enum place {
    PLACE_NOWHERE,  /* only its type matters */
    PLACE_FRAME,    /* a local variable or a parameter */
    PLACE_DATA,     /* in this file */
    PLACE_CODE,     /* a procedure in this file */
    PLACE_EXTERNAL, /* in another file */
};

/* A record's format, or an array's elements. */
struct shape {
    enum type type;
    uint32_t size;         /* of one, in bytes */
    struct format *format; /* of a record */
};

/* A parameter of a procedure, as its callers see it. */
struct parameter {
    struct shape shape;
    bool is_reference; /* the address is passed */
    bool is_procedure; /* its address is passed, and then the frame outside it */
    struct parameter *next;
};

struct procedure;

struct entity {
    enum place place;
    bool is_array;
    bool is_procedure;
    bool is_label;
    bool is_reference;  /* it holds the address of the thing */
    struct shape shape; /* of an element, if it is an array. Of the result, if it is a procedure */
    int32_t first;      /* the number of an array's first element */
    int32_t offset;     /* in the frame, the data or the code */
    uint32_t symbol;    /* its number in the object file */
    uint32_t length;    /* the bytes that fill it, if it has a value from the start */
    struct icode_text name;       /* of a procedure */
    struct parameter *parameters; /* of a procedure, if the I-code is Pascal's */
    struct procedure *owner;      /* that has it in its frame, or that it is defined in */
    bool is_parameter;   /* a procedure that was passed. Its address and a frame are in memory */
    bool is_forward;     /* its body comes later */
    bool is_jumped_into; /* a label that another procedure goes to */
    /* For a variable in the frame. */
    uint32_t uses;     /* more if they are in loops */
    bool has_address;  /* so it must be in memory */
    bool is_in_range;  /* what is stored in it always fits its type */
    bool is_brief;     /* it is set once, and used soon after, with no label between */
    int32_t first_use; /* the numbers of statements */
    int32_t last_use;
    int32_t home; /* the register that it is kept in, or -1 */
    struct entity *next_local;
};

struct field {
    struct shape shape;
    bool is_array;
    int32_t first;
    uint32_t count; /* of elements */
    uint32_t offset;
};

struct format {
    uint32_t size;
    uint32_t field_count;
    struct field *fields;
};

/* ---- Trees ---- */

enum op {
    OP_NUMBER,  /* value */
    OP_REAL,    /* in the data, at value */
    OP_ADDRESS, /* of an entity, and value more */
    OP_LOAD,    /* what is at address a */
    OP_ADD,
    OP_SUBTRACT,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_REMAINDER,
    OP_DIVIDE_UNSIGNED,
    OP_REMAINDER_UNSIGNED,
    OP_AND,
    OP_OR,
    OP_XOR,
    OP_SHIFT_LEFT,
    OP_SHIFT_RIGHT, /* zeros come in at the top */
    OP_NEGATE,
    OP_NOT,
    OP_COMPARE, /* 1 or 0, by the condition in value */
    OP_TO_REAL,
    OP_TO_WORD, /* towards 0 */
};

struct node {
    enum op op;
    enum type type; /* of a load, what is in memory. Of the others, TYPE_WORD or TYPE_DOUBLE */
    int32_t value;
    struct entity *entity;
    struct node *a;
    struct node *b;
};

/* Conditions. The lowest bit makes the opposite. */
enum condition {
    IF_EQUAL,
    IF_NOT_EQUAL,
    IF_LESS,
    IF_NOT_LESS,
    IF_GREATER,
    IF_NOT_GREATER,
    IF_BELOW, /* the same without signs */
    IF_NOT_BELOW,
    IF_ABOVE,
    IF_NOT_ABOVE,
};

/* tree.c: these make the simplest tree that means the same. */
struct node *tree_number(int32_t value);
struct node *tree_address(struct entity *entity, int32_t more);
struct node *tree_load(enum type type, struct node *address);
struct node *tree_unary(enum op op, enum type type, struct node *a);
struct node *tree_binary(enum op op, struct node *a, struct node *b);
struct node *tree_to_real(struct node *a);
struct node *tree_to_word(struct node *a);
/* Whether two of this are as good as one: it takes no work, and is the same later. */
bool tree_is_plain(const struct node *node);

/* ---- Statements ---- */

enum statement_kind {
    DO_STORE,   /* b at address a */
    DO_COPY,    /* value bytes from address b to address a */
    DO_CALL,    /* a is the address of the procedure, or entity is the procedure */
    DO_JUMP,    /* to label value */
    DO_JUMP_IF, /* a and b are compared */
    DO_LABEL,
    DO_RETURN,  /* with a, if there is one */
    DO_LEAVE,   /* to the label that is entity, in another procedure, whose frame is at a */
    DO_LAND,    /* that comes here */
    DO_RESERVE, /* moves the end of the stack down by a. The result is where it is then */
};

struct argument {
    struct node *value; /* or the address of a record */
    uint32_t size;      /* of a record, and otherwise 0 */
    struct argument *next;
};

struct statement {
    enum statement_kind kind;
    enum type type; /* of what is stored, or of a call's result */
    enum condition condition;
    int32_t value;
    struct node *a;
    struct node *b;
    struct entity *entity;
    struct entity *result; /* where a call's result goes, or null */
    struct argument *arguments;
    struct statement *next;
};

/* A procedure that has been read. */
struct procedure {
    struct entity *entity;
    uint32_t memory_used;      /* before this */
    struct procedure *outside; /* that this one is defined in, or null */
    struct entity *link;       /* a parameter with the address of its frame, or null */
    struct entity *frame;      /* stands for the start of this one's own frame */
    struct entity *main_frame; /* where the main program keeps that address, if it does */
    bool is_program;           /* Pascal's main program */
    bool has_parameters;       /* and all are known */
    bool has_reserved;         /* it has DO_RESERVE */
    struct statement *first;
    struct statement *last;
    uint32_t argument_size;
    uint32_t frame_size;
    int32_t label_count;
    bool can_be_resumed;   /* it calls setjmp, or has a label that others go to. So its variables
                              must be in memory */
    struct entity *result; /* where a record that is returned is kept */
    struct entity *locals; /* linked through next_local */
};

/* ---- Memory and mistakes ---- */

/* memory.c. The memory is all given back at once. */
void native_start_memory(void);
void *native_allocate(uint32_t size); /* it is filled with zeros */
uint32_t native_memory_used(void);
void native_forget(uint32_t old_use);   /* gives back all since that much was used */
bool native_is_kept(const void *thing); /* whether its memory hasn't been given back */
/* Notes that something is wrong. Only the first is kept. The work goes on, without sense. */
void native_fail(const char *message);
const char *native_failure(void); /* null if all is well */

/* ---- The parts ---- */

/* Compiles a file of I-code. The result is in object.h. Returns false if it can't. */
bool native_compile(const uint8_t *code, uint32_t size);

/* Gives registers to variables, from first_register. Returns how many it used. */
uint32_t variables_choose(struct procedure *procedure, uint32_t first_register, uint32_t count);
void generate_procedure(struct procedure *procedure);

#endif
