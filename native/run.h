/* Running native programs, and the C library that they use. The library is in the kernel, so a
   program has only its own code.

   A program and its variables are in Panos's memory, and so is its stack. All its addresses are
   Panos's, with 32 bits. The library's procedures are given the address of their arguments, which
   are words in a row, or two for a real number. */
#ifndef RUN_H
#define RUN_H

#include "../disc/filing.h"
#include "../panos/io.h"
#include "../panos/machine.h"
#include "../panos/program_private.h"
#include "object.h"
#include "target.h"

/* ---- load.c ---- */

/* Whether a file in memory is a native program. */
bool native_is_program(const void *file, uint32_t length);
/* Runs one. "ended" gets what it ended with. */
result_t native_run(result_t *ended, const void *file, uint32_t length,
                    const struct program_request *request);
/* If a native program is going on at this address, and it should stop, returns where it must go
   instead. Otherwise returns the same. An interrupt calls this. */
uintptr_t native_interrupted(uintptr_t place);

/* ---- link.c ---- */

/* Joins object files. Returns false, and says why with native_failure, if that can't be done. The
   result is then in object.h. */
void link_start(void);
void link_add(const void *file, uint32_t length);
bool link_finish(void);
/* The name that the message is about, or null. */
const char *link_name(void);

/* ---- The library ---- */

enum library_kind {
    LIBRARY_WORD, /* a procedure with a word as its result, or none */
    LIBRARY_REAL, /* with a real number */
    LIBRARY_CODE, /* native code, which is called just as it is */
    LIBRARY_DATA, /* a place in struct library_data */
};

struct library_entry {
    const char *name;
    enum library_kind kind;

    union {
        uint32_t (*word)(const uint32_t *arguments);
        double (*real)(const uint32_t *arguments);
        void (*code)(void);
        uint32_t offset;
    } is;
};

/* library.c */
const struct library_entry *library_find(const char *name);
const struct library_entry *library_search(const struct library_entry *list, uint32_t count,
                                           const char *name);

enum {
    MOST_FILES = 7,
};

/* What stdio.h says about a file. */
struct library_file {
    address_t next;
    int32_t count;
    address_t base;
    uint32_t flags;
    uint32_t number;
};

enum {
    MOST_ARGUMENTS = 64, /* with the program's name */
    DIGITS_SIZE = 84,
};

/* What is behind each of a program's files. */
struct library_stream {
    stream_t stream;
    bool is_open;
    bool is_disc;
    int32_t given_back; /* by ungetc, or NO_CHARACTER */
};

/* What the library keeps for a program, and what a program can see of it. There is a new one for
   each program, and it begins as 0. So a program that runs another doesn't lose its files. */
struct library_data {
    struct library_file files[MOST_FILES];
    int32_t error;
    uint32_t argument_count;
    address_t arguments[MOST_ARGUMENTS + 1]; /* argv. The last is always 0 */
    char digits[DIGITS_SIZE];                /* that ecvt gives */
    struct library_stream streams[MOST_FILES];
};

extern struct library_data *library_data;

/* What came after the program's name in the command. */
struct library_line {
    const char *text;
    uint32_t length;
};

extern struct library_line library_line;

/* Works out the program's arguments, and opens the files that it begins with. This can end the
   program, so that must be running. (lib_start.c) */
void library_start(struct library_data *data, const struct program_request *request,
                   bool is_pascal);
void library_finish(void); /* closes the files */

address_t library_allocate(uint32_t size); /* 0 if there is no room */
double library_real(const uint32_t *arguments);
char *library_text(uint32_t address);
void library_put(struct library_file *file, uint32_t c);
int32_t library_get(struct library_file *file);
void library_unget(struct library_file *file, int32_t c);
void library_exit(int32_t result);

/* ---- The processor's part ---- */

/* Makes code that calls a procedure of the library. It has room for THUNK_SIZE bytes. */
enum {
    THUNK_SIZE = 40,
};

void start_make_thunk(uint8_t *to, const struct library_entry *entry);
void start_change(uint8_t *place, enum change_kind kind, uintptr_t to);
void start_sync(const void *code, uint32_t size); /* the processor may have old code in a cache */
/* Calls main with the stack that ends at an address. */
int32_t start_enter(uintptr_t entry, uintptr_t stack, uint32_t count, uint32_t list);
void start_set_jump(void);
void start_take_jump(void);
#ifdef __arm__
void start_divide(void);
void start_divide_unsigned(void);
#endif

#endif
