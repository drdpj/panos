/* Reading I-code. Its instructions are single characters, and some have a number or a text after
   them. The highest byte of a number is first. */
#ifndef ICODE_H
#define ICODE_H

#include "native.h"

/* The instructions that the compilers use. The characters are those of the specification from 1984.
   Those from 80 up are Lattice Logic's own, and their names are ours. */
enum icode {
    ICODE_NEW_LINE = '\n',
    ICODE_OR = '!',
    ICODE_IF_NOT_EQUAL = '#',
    ICODE_DEFINE = '$',
    ICODE_XOR = '%',
    ICODE_AND = '&',
    ICODE_TEXT = '\'',
    ICODE_IF_NOT_GREATER = '(',
    ICODE_IF_NOT_LESS = ')',
    ICODE_MULTIPLY = '*',
    ICODE_ADD = '+',
    ICODE_SUBTRACT = '-',
    ICODE_DIVIDE = '/',
    ICODE_LABEL = ':',
    ICODE_END = ';',
    ICODE_IF_LESS = '<',
    ICODE_IF_EQUAL = '=',
    ICODE_IF_GREATER = '>',
    ICODE_COMPARE = '?',
    ICODE_NAME = '@',
    ICODE_FILL = 'A',
    ICODE_BACK = 'B',
    ICODE_REAL = 'D',
    ICODE_CALL = 'E',
    ICODE_FORWARD = 'F',
    ICODE_EXTERNAL_NAME = 'G', /* of the procedure that is defined next */
    ICODE_PROGRAM = 'H',       /* the main program begins */
    ICODE_JUMP = 'J',
    ICODE_USER_LABEL = 'L',
    ICODE_NUMBER = 'N',
    ICODE_LINE = 'O',
    ICODE_DIVIDE_REAL = 'Q',
    ICODE_RETURN = 'R',
    ICODE_STORE = 'S',
    ICODE_NEGATE = 'U',
    ICODE_RESULT = 'V',
    ICODE_SWITCH = 'W',
    ICODE_RAISE = 'X', /* a whole number to a power */
    ICODE_SHIFT_LEFT = '[',
    ICODE_NOT = '\\',
    ICODE_SHIFT_RIGHT = ']',
    ICODE_RECORD_FORMAT = '^', /* Pascal's ICODE_FORMAT */
    ICODE_CASE = '_',          /* a place that a switch goes to */
    ICODE_ELEMENT = 'a',
    ICODE_BOUNDS = 'b',
    ICODE_DIMENSION = 'd',
    ICODE_IF_ZERO = 'k',
    ICODE_LANGUAGE = 'l',
    ICODE_EVENT = 'e', /* something has gone wrong */
    ICODE_FOR = 'f',
    ICODE_POINTER = 'g', /* what is in a pointer, which mustn't be nil */
    ICODE_FIELD = 'n',
    ICODE_ARGUMENT = 'p',
    ICODE_IF_NOT_ZERO = 't',
    ICODE_ADD_TO_ADDRESS = 'u',
    ICODE_ABSOLUTE = 'v',
    ICODE_RAISE_REAL = 'x',
    ICODE_CONTROL = 'z', /* only Pascal's files begin with it */
    ICODE_START = '{',
    ICODE_FINISH = '}',
    ICODE_COMPARE_VALUE_UNSIGNED =
        0xA2, /* these two have a condition after them, and make 1 or 0 */
    ICODE_COMPARE_VALUE = 0xC3,
    ICODE_NEXT_VARIANT = 0xAC,
    ICODE_DIVIDE_UNSIGNED = 0xAF,
    ICODE_ADD_ELEMENT = 0xB1, /* to a set */
    ICODE_ADD_RANGE = 0xB2,
    ICODE_CHECK_INDEX = 0xB6, /* of an array whose bounds are parameters */
    ICODE_COMPARE_UNSIGNED = 0xBF,
    ICODE_ADDRESS = 0xC1,
    ICODE_COPY = 0xC4,    /* the item on the top again */
    ICODE_VALUE = 0xC5,   /* what the item on the top is now, even if it changes later */
    ICODE_BOOLEAN = 0xC2, /* makes a word from it */
    ICODE_FORMAT = 0xC6,
    ICODE_IS_IN = 0xC9,      /* a set */
    ICODE_COPY_ARRAY = 0xCC, /* an array whose bounds are parameters, so that it can be changed */
    ICODE_MODULUS = 0xCD,    /* which is never negative */
    ICODE_REMAINDER = 0xCE,
    ICODE_ROUND = 0xCF,
    ICODE_DROP = 0xD0,
    ICODE_RANGE = 0xD2, /* defines one */
    ICODE_SWAP = 0xD3,
    ICODE_TO_WORD = 0xD4,
    ICODE_USE_WITH = 0xD5,
    ICODE_FOLLOW = 0xD6, /* a pointer to a type */
    ICODE_TO_REAL = 0xD8,
    ICODE_EMPTY_SET = 0xDA,
    ICODE_WITH = 0xDB, /* keeps the place of a record, with a number */
    ICODE_END_WITH = 0xDD,
    ICODE_SHORT_NUMBER = 0xE2,
    ICODE_COMPARE_TEXTS = 0xE3,
    ICODE_FIX_PLACE = 0xE5, /* the item stays where it is now, even if a pointer to it changes */
    ICODE_FOR_RANGE = 0xE6, /* what the variable of the next ICODE_FOR can be */
    ICODE_CALL_VALUE = 0xE7,
    ICODE_IS_IN_FOR_JUMP = 0xE9,
    ICODE_COPY_TEXT = 0xED,
    ICODE_ELEMENTS = 0xEF,  /* the type of what is filled next */
    ICODE_PROCEDURE = 0xF0, /* makes a pointer into a procedure */
    ICODE_CHECK_RANGE = 0xF2,
    ICODE_SIZE = 0xFA,
    ICODE_VARIANTS = 0xFB, /* these come between a record's fields */
    ICODE_REMAINDER_UNSIGNED = 0xFC,
    ICODE_END_VARIANTS = 0xFD,
};

void icode_start(const uint8_t *code, uint32_t size);
bool icode_has_more(void);
uint32_t icode_line(void); /* of the program, for messages */
void icode_set_line(uint32_t line);
enum icode icode_next(void);
uint32_t icode_byte(void);
uint32_t icode_short(void);
int32_t icode_word(void);
struct icode_text icode_text(void);
struct icode_text icode_name(void); /* up to a comma */
struct icode_text icode_digits(uint32_t length);

#endif
