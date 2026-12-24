/* What the pascal_*.c files share: the library of Pascal programs. A procedure that Acorn's
   compiler calls PASCAL_GET is pascal_get here. Its arguments are words in a row. */
#ifndef PASCAL_LIBRARY_H
#define PASCAL_LIBRARY_H

#include "library.h"

/* ---- Files (pascal_file.c, pascal_open.c) ---- */

enum {
    LONGEST_PASCAL_NAME = 128,
};

enum pascal_mode {
    MODE_CLOSED,
    MODE_READING,
    MODE_WRITING,
};

/* A file variable has the address of the file's buffer, which has room for one element. This is
   what is known about the file. */
struct pascal_file {
    address_t variable;
    address_t buffer;
    uint32_t size; /* of an element */
    uint32_t name_length;
    enum pascal_mode mode;
    stream_t stream;
    bool is_used;
    bool is_text;
    bool is_temporary; /* the name is ours, and the file goes when the program ends */
    bool is_console;
    bool is_standard; /* it is what Panos has for "input" or "output" */
    /* Reading. An element is only read when something wants it, so that a program can ask a
       question before it waits for the answer. */
    bool is_loaded;
    bool is_at_end;
    bool is_at_line_end;
    bool is_in_line;                /* a line has begun. For writing too */
    char name[LONGEST_PASCAL_NAME]; /* on the disc, if it has one */
};

struct pascal_file *pascal_find_file(address_t value); /* by what the variable has */
struct pascal_file *pascal_file_of(address_t variable, uint32_t size); /* makes one if need be */
void pascal_open(struct pascal_file *file, enum pascal_mode mode);
void pascal_close_file(struct pascal_file *file);
struct pascal_file *pascal_new_file(address_t variable, uint32_t size);
/* The one with some number, or null after the last. */
struct pascal_file *pascal_file_number(uint32_t number);
void pascal_finish(void);

void pascal_load(struct pascal_file *file); /* the next element, if it isn't there yet */
void pascal_next(struct pascal_file *file);
char pascal_character(struct pascal_file *file); /* the one that is next */
void pascal_put_character(struct pascal_file *file, char c);
struct pascal_file *pascal_input(void); /* that is being read */

/* ---- Mistakes (pascal_error.c) ---- */

/* Says what is wrong, and ends the program. */
_Noreturn void pascal_fail(const char *message);
_Noreturn void pascal_fail_with(const char *message, const char *name, uint32_t length);
/* The same for a file. The program ends with Panos's own error, which says more. */
_Noreturn void pascal_fail_file(const char *message, const struct pascal_file *file,
                                result_t error);

/* ---- The names ---- */

const struct library_entry *pascal_find(const char *name);

/* clang-format off */
#define PASCAL_WORDS(X) \
    X("PASCAL_SELIN", select_input) X("PASCAL_READI", read_integer) X("PASCAL_READLN", read_line) \
    X("PASCAL_WRITE", write) X("PASCAL_EOLN", eoln) X("PASCAL_EOF", eof) X("PASCAL_NEW", new) \
    X("PASCAL_DISPOS", dispose) X("PASCAL_VDISPO", dispose_value) \
    X("PASCAL_FDISPO", dispose) X("PASCAL_VFDISP", dispose_value) X("PASCAL_INIT", init) \
    X("PASCAL_EOJ", end) X("PASCAL_SAFETY", safety) X("PASCAL_CLOSE", close) \
    X("PASCAL_READC", read_character) X("PASCAL_GET", get) X("PASCAL_PUT", put) \
    X("PASCAL_ASSOC", associate) X("PASCAL_ASSOC_COMPLETE", associate_complete) \
    X("PASCAL_PAGE", page) X("PASCAL_REWRITE", rewrite) X("PASCAL_RESET", reset) \
    X("PASCAL_REWRITE_FILE", rewrite_file) X("PASCAL_RESET_FILE", reset_file) \
    X("native fault", fault) X("native round", round) X("native trunc", trunc) X("native copy", copy) \
    X("native order", order) X("native set add", set_add) X("native set join", set_join) \
    X("native set common", set_common) X("native set remove", set_remove) \
    X("native set within", set_within)

#define PANOS_WORDS(X) \
    X("FINDINPUT", find_input) X("FINDOUTPUT", find_output) X("CLOSESTREAM", close_stream) \
    X("SREADBYTE", read_byte) X("SWRITEBYTE", write_byte) X("TIME", time) \
    X("XOSBYTE", os_byte) X("OSWORD", os_word)

#define PASCAL_REALS(X) \
    X("PASCAL_READR", read_real) X("MD_LN", ln) X("MD_SQRT", sqrt)
/* clang-format on */

#define DECLARE_PASCAL_WORD(name, function) uint32_t pascal_##function(const uint32_t *arguments);
#define DECLARE_PASCAL_REAL(name, function) double pascal_##function(const uint32_t *arguments);

PASCAL_WORDS(DECLARE_PASCAL_WORD)
PANOS_WORDS(DECLARE_PASCAL_WORD)
PASCAL_REALS(DECLARE_PASCAL_REAL)

#endif
