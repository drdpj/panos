/* An object file: the native code and data for a part of a program, or for all of one.

   The file has a header, the code, the data that doesn't begin as 0, the symbols, the places to
   change, and the symbols' names. All numbers have the lowest byte first. */
#ifndef OBJECT_H
#define OBJECT_H

#include "native.h"

enum {
    OBJECT_MAGIC = 0x54414E50, /* "PNAT" */
    OBJECT_VERSION = 1,
};

enum machine {
    MACHINE_X86 = 1,
    MACHINE_ARM = 2,
    MACHINE_A64 = 3,
};

struct object_header {
    uint32_t magic;
    uint32_t version;
    uint32_t machine;
    uint32_t code_size;
    uint32_t data_size;
    uint32_t zero_size; /* of what follows the data in memory, and isn't in the file */
    uint32_t symbol_count;
    uint32_t change_count;
    uint32_t name_size;
};

enum section {
    SECTION_NONE, /* the symbol is in another file */
    SECTION_CODE,
    SECTION_DATA,
    SECTION_ZERO,
};

struct symbol {
    uint32_t name; /* where it is in the names. 0 if only this file can use it */
    uint32_t section;
    uint32_t value;
};

/* How a place must be changed when it is known where a symbol is. */
enum change_kind {
    CHANGE_WORD,     /* the symbol's address in Panos is added to the word there */
    CHANGE_CALL_X86, /* the word there is a distance, from the byte after it */
    CHANGE_CALL_ARM, /* 24 bits, in words, from 8 bytes further */
    CHANGE_CALL_A64, /* 26 bits, in words */
    CHANGE_WORD_A64, /* as the first, but it is in two instructions, with 16 bits each */
};

struct change {
    uint32_t section; /* where the place is */
    uint32_t offset;
    uint32_t symbol;
    uint32_t kind;
};

/* ---- Making one ---- */

void object_start(void);
/* Adds a symbol, or finds one that has the same name. The name can be empty. */
uint32_t object_symbol(const uint8_t *name, uint32_t length);
void object_define(uint32_t symbol, enum section section, uint32_t value);
bool object_is_defined(uint32_t symbol);
uint32_t object_symbol_count(void);
bool object_symbol_is(uint32_t symbol, const char *name);
bool object_is_used(uint32_t symbol);

uint32_t object_code_size(void);
void object_add_code(uint8_t byte);
void object_add_code_word(uint32_t word);
uint32_t object_get_code(uint32_t offset); /* a word */
void object_put_code(uint32_t offset, uint32_t word);

uint32_t object_data_size(void);
void object_add_data(uint32_t value, uint32_t bytes);
void object_align_data(uint32_t alignment);
uint32_t object_reserve_zeros(uint32_t bytes); /* returns where they are */

void object_add_change(enum section section, uint32_t offset, uint32_t symbol,
                       enum change_kind kind);

/* How large the file is, and writes it. */
uint32_t object_file_size(void);
void object_write(uint8_t *to);

#endif
