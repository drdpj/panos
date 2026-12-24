/* What the parts of DecodeArg share. The names are ours. */
#ifndef DECODE_PRIVATE_H
#define DECODE_PRIVATE_H

#include "decode_arg.h"
#include "machine.h"

/* The errors. Those in a key string have FACILITY_KEY_STRING, and those in what the user typed
   have FACILITY_PARAMETER. error_file.h has their messages. */
enum {
    DECODE_BAD_INFORMATION = 0, /* this isn't from DecodeInit */
    DECODE_WRONG_TYPE = 1,
    DECODE_INDEX_TOO_HIGH = 2,
    DECODE_INDEX_ZERO = 3,
    DECODE_UNKNOWN_KEYWORD = 4,
    DECODE_NO_DELIMITER = 5,
    DECODE_NO_NAME = 6,
    DECODE_LONG_WORD = 7,
    DECODE_NO_OPTION = 8,
    DECODE_TWO_TYPES = 9,
    DECODE_BAD_QUANTITY = 10,
    DECODE_LARGE_QUANTITY = 11,
    DECODE_OPTION_TWICE = 15,
    DECODE_NO_BRACKET = 16,
    DECODE_NOTHING_ESCAPED = 17,
    DECODE_NO_QUOTE = 19,
    DECODE_HELP_AND_IDENTIFY = 21,
    DECODE_DEFAULT_WITH_EXACT = 22,
    DECODE_TOO_MANY_VALUES = 23,
    DECODE_NO_KEYWORD_FOR = 24,
    DECODE_VALUE_NEEDED = 26,
    DECODE_TOO_FEW_VALUES = 27,
    DECODE_NOT_A_KEYWORD = 30,
    DECODE_HELP = 31,
    DECODE_IDENTIFY = 32,
    DECODE_NO_SUBSTITUTE = 33,
    DECODE_NO_ANGLE_BRACKET = 34,
    DECODE_MINUS_NEEDS_FILE = 36,
    DECODE_AMBIGUOUS = 37,
    DECODE_NOTHING_AFTER_COMMA = 38,
    DECODE_NO_FILE = 41,
    DECODE_NO_FILES = 42,
};

enum {
    ANY_COUNT = 0x3FFFFFFF,   /* for text that ends with a zero byte */
    DECODE_NAME_COUNT = 41,   /* the longest name of an argument */
    DECODE_BUFFER_SIZE = 256, /* and the longest value */
};

/* The types of argument, in the order that a set of types has their bits. */
enum argument_type {
    ARGUMENT_STATE = 0,
    ARGUMENT_INTEGER = 1,
    ARGUMENT_CARDINAL = 2,
    ARGUMENT_BOOLEAN = 3,
    ARGUMENT_FILE = 4,
    ARGUMENT_REST = 5,
    ARGUMENT_LITERAL = 6,
    ARGUMENT_STRING = 7,
};

enum {
    TEXT_TYPES = 1 << ARGUMENT_FILE | 1 << ARGUMENT_REST | 1 << ARGUMENT_LITERAL |
        1 << ARGUMENT_STRING,
    ALL_TYPES = 0xFF,
};

/* A value of an argument. If it was wrong, the content is the information for its error. */
struct value {
    result_t error;
    uint32_t content; /* a number, or the address of a string */
};

/* A keyword, and what the user gave for it. These are in the heap, in a list. */
struct keyword {
    address_t next;
    address_t names; /* a string, such as "Verbose=Verbosity" */
    uint32_t type;
    uint32_t quantity;         /* how many values it has */
    uint32_t present;          /* was its name given? */
    uint32_t state;            /* was it given without "no"? */
    uint32_t size;             /* how many values there is room for */
    address_t values;          /* an array of struct value */
    address_t files;           /* and one of struct directory_information, for files */
    uint32_t only_by_name;     /* option K */
    uint32_t presence_matters; /* option P */
    uint32_t can_have_no;      /* option N */
    address_t extension;       /* a string, or NIL */
    uint32_t least_quantity;   /* 1 for option A */
    uint32_t most_quantity;    /* 0 for a state */
    uint32_t exact;            /* must it have the most? */
    uint32_t next_index;       /* where the next value goes, from 0 */
};

/* What DecodeInit makes. */
struct decoded {
    char password[8]; /* shows that it is one of these */
    address_t keywords;
};

static inline struct keyword *Decode_Keyword(address_t keyword)
{
    return AT(keyword);
}

/* ---- decode_scan.c: errors, characters and words ---- */

/* The text that is being read, and the first error in it. */
struct scanner {
    result_t error;
    uint32_t facility; /* for errors: it depends on whose text it is */
    const char *text;
    uint32_t length;
    uint32_t offset;      /* of the next character */
    uint32_t last_offset; /* of the one before */
    bool quoted;          /* was the last word in quotes? */
    bool escaped;         /* did the last character have a '\' in front? */
};

extern struct scanner scanner;

result_t Decode_KeyError(uint32_t code, const char *text, uint32_t count);
result_t Decode_UserError(uint32_t code, const char *text, uint32_t count);
bool Decode_Ok(void);
void Decode_SetError(uint32_t code);
void Decode_SetErrorWithString(uint32_t code, address_t string);

void Decode_Select(const char *text, uint32_t count);
bool Decode_Next(char *c);
bool Decode_Peek(char *c);
void Decode_Back(void);
bool Decode_NextEscaped(char *c);
bool Decode_IsSpace(char c);
void Decode_SkipSpace(void);
bool Decode_NextIsName(void);
bool Decode_ReadWord(bool brackets, const char *endings, address_t *word);

/* ---- decode_store.c: strings and records in the heap ---- */

const char *Decode_Text(address_t string);
address_t Decode_Keep(char *string);
void Decode_DisposeString(address_t *string);
void Decode_New(address_t *address, uint32_t size);
void Decode_Dispose(address_t *address);

/* ---- decode_find.c: finding a keyword by its name ---- */

bool Decode_FindKeyword(const char *word, address_t keywords, address_t *keyword, result_t *error);
bool Decode_IsValid(address_t arguments);
result_t Decode_FindArgument(address_t arguments, const char *name, uint32_t count, uint32_t types,
                             address_t *keyword);

/* ---- decode_keys.c: the key string ---- */

bool Decode_ParseKeys(address_t arguments, const char *keys, uint32_t count);

/* ---- decode_values.c ---- */

void Decode_AddFromString(struct keyword *keyword, address_t *string);
void Decode_RemoveValues(struct keyword *keyword);

/* ---- decode_text.c: what the user typed ---- */

bool Decode_ParseText(address_t keywords, const char *text, uint32_t count);

/* ---- decode_get.c ---- */

result_t Decode_GiveText(address_t string, char *value, uint32_t value_count, uint32_t *length);

/* ---- decode_help.c ---- */

void Decode_LookForHelp(address_t keywords, const char *text, uint32_t count);

#endif
