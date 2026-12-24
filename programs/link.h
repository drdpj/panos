/* The procedures of Panos that programs can call. Each file link_*.c has some of them, by module.

   A program puts the arguments on its stack. The first has the lowest address, and each takes a
   word. An address there is one of the program's, so P makes a pointer from it. */
#ifndef LINK_H
#define LINK_H

#include "../cpu/cpu.h"
#include "../panos/machine.h"

/* The C for one procedure. It is given the arguments, and returns what R0 should be. */
typedef uint32_t (*link_call_t)(const uint32_t *a);

struct link_version {
    link_call_t call;
    uint32_t words; /* of arguments. They are taken off the stack when it returns */
};

/* A procedure, and the version of it that signals its errors. Where Panos has only one, it is here
   twice. */
struct link_procedure {
    const char *name;
    struct link_version plain;
    struct link_version signalling;
};

struct link_module {
    const char *name;
    const struct link_procedure *procedures;
    uint32_t count;
};

#define LINK_MODULE(name, procedures) {name, procedures, sizeof(procedures) / sizeof *(procedures)}

/* The address in an argument, as a pointer. Programs can have other things in its highest byte. */
#define P(n) AT(a[n] & CPU_ADDRESS_BITS)

/* Make the C for a procedure: one that returns something, and one that doesn't. */
#define VALUE(name, call)                                                                          \
    static uint32_t name(const uint32_t *a)                                                        \
    {                                                                                              \
        (void)a;                                                                                   \
        return (uint32_t)(call);                                                                   \
    }
#define ACTION(name, call)                                                                         \
    static uint32_t name(const uint32_t *a)                                                        \
    {                                                                                              \
        (void)a;                                                                                   \
        call;                                                                                      \
        return 0;                                                                                  \
    }

enum {
    LINK_FILE_COUNT = 9,
};

/* The modules in one of the files. */
struct link_file {
    const struct link_module *modules;
    uint32_t count;
};

#define LINK_FILE(modules) {modules, sizeof(modules) / sizeof *(modules)}

extern const struct link_file link_io;
extern const struct link_file link_file;
extern const struct link_file link_directory;
extern const struct link_file link_program;
extern const struct link_file link_store;
extern const struct link_file link_arguments;
extern const struct link_file link_time;
extern const struct link_file link_text;
extern const struct link_file link_system;

#endif
