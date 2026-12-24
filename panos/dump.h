/* Dump: writes a program's memory to a file, for a debugger to look at after the program has gone
   wrong. The names of the procedures are Acorn's.

   The file begins with a table. It has a header, and then a part for each of the things that are
   dumped. A part is a struct dump_part, and then as many of struct dump_piece as it says. After
   the table comes what each piece is, in the same order. */
#ifndef DUMP_H
#define DUMP_H

#include "programs.h"

/* What can be dumped. The bits of "wanted" have these numbers. */
enum {
    DUMP_PLACE = 0, /* where the program had got to, and its registers */
    DUMP_ENTRY = 1, /* a word: the procedure that is the program */
    DUMP_CODE = 2,  /* a word: where its code begins */
    DUMP_PURE = 3,  /* its four sections, as in loader.h */
    DUMP_READ_ONLY = 4,
    DUMP_WRITEABLE = 5,
    DUMP_UNINITIALISED = 6,
    DUMP_STACK = 7,
    DUMP_MODULES = 8, /* the entry of each module */
    DUMP_HEAP = 9,    /* each block that it has */
    DUMP_PART_COUNT = 10,
};

struct dump_header {
    uint32_t magic;
    uint32_t wanted;
    uint32_t size; /* of the whole table */
};

struct dump_part {
    uint32_t number;
    uint32_t count; /* of the pieces */
};

struct dump_piece {
    uint32_t offset; /* where it is in the file */
    address_t address;
    uint32_t length;
};

/* "place" can be NIL, and then there is none in the file. */
result_t Dump_Dump(const char *name, uint32_t count, uint32_t wanted, address_t place);

/* The same, but an error is signalled and not returned. */
void Dump_XDump(const char *name, uint32_t count, uint32_t wanted, address_t place);

#endif
