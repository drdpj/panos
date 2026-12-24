/* Loader: loads relocatable images, "prog-rif", and links them to Panos. The names of the
   procedures are Acorn's, but for those that say otherwise.

   A program can call Panos's procedures, and use some of its variables, by the names of a module
   and of something in it, such as "IO" and "SReadByte". A program can give more names to things of
   its own, for the programs that it runs. */
#ifndef LOADER_H
#define LOADER_H

#include "panos.h"

/* A module of Panos or of a program, and the names in it. It is in Panos's memory. A name is a
   byte with its length, and then its characters. */
struct loader_module {
    address_t next;
    address_t name;
    address_t data;       /* the first struct loader_data */
    address_t procedures; /* the first struct loader_procedure */
};

/* Something in a module, that isn't a procedure. */
struct loader_data {
    address_t next;
    address_t name;
    uint32_t value;
    address_t program; /* the struct loaded_program that made it. Those of Panos don't have this */
};

/* A procedure in a module. The names of those that signal their errors have an X in front, which
   isn't in the name here. */
struct loader_procedure {
    address_t next;
    address_t name;
    address_t procedure;
    address_t signalling; /* the one that signals its errors */
    address_t program;    /* as in struct loader_data */
};

/* The first of Panos's own modules, or NIL. Whatever runs programs must set this, as it knows how
   they call Panos. The name is ours. Acorn: +0C in module 19's variables */
extern address_t loader_panos_modules;

/* Give names to things. (loader_declare.c) */
result_t Loader_DeclareData(const char *module, uint32_t module_count, const char *name,
                            uint32_t name_count, uint32_t value);
result_t Loader_DeclareProc(const char *module, uint32_t module_count, const char *name,
                            uint32_t name_count, address_t procedure, address_t signalling);
void Loader_DeclarePanosData(const char *module, uint32_t module_count, const char *name,
                             uint32_t name_count, void *data);

/* The same, but an error is signalled and not returned. */
void Loader_XDeclareData(const char *module, uint32_t module_count, const char *name,
                         uint32_t name_count, uint32_t value);
void Loader_XDeclareProc(const char *module, uint32_t module_count, const char *name,
                         uint32_t name_count, address_t procedure, address_t signalling);

/* Finds a procedure by its names. (loader_find.c) */
result_t Loader_FindProcedure(const char *module, uint32_t module_count, const char *name,
                              uint32_t name_count, address_t *procedure);

/* ---- The program that is running (loader.c) ---- */

/* The parts of a program. They are in this order in its file too, but for the last, which has only
   a size there. */
enum {
    SECTION_PURE = 0,      /* its code. Nothing changes it */
    SECTION_READ_ONLY = 1, /* its constants, and then the tables that link its modules */
    SECTION_WRITEABLE = 2,
    SECTION_UNINITIALISED = 3, /* variables that begin as 0 */
    SECTION_COUNT = 4,
};

struct program_section {
    address_t address;
    uint32_t size;
};

struct loader_information {
    struct program_section sections[SECTION_COUNT];
    address_t entry; /* the procedure that is the program */
    address_t stack;
};

/* Needs a program to be running. */
void Loader_GetProgramInfo(struct loader_information *information);

#endif
