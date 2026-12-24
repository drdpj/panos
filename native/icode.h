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
    ICODE_JUMP = 'J',
    ICODE_USER_LABEL = 'L',
    ICODE_NUMBER = 'N',
    ICODE_LINE = 'O',
    ICODE_DIVIDE_REAL = 'Q',
    ICODE_RETURN = 'R',
    ICODE_STORE = 'S',
    ICODE_NEGATE = 'U',
    ICODE_RESULT = 'V',
    ICODE_SHIFT_LEFT = '[',
    ICODE_NOT = '\\',
    ICODE_SHIFT_RIGHT = ']',
    ICODE_ELEMENT = 'a',
    ICODE_BOUNDS = 'b',
    ICODE_DIMENSION = 'd',
    ICODE_IF_ZERO = 'k',
    ICODE_LANGUAGE = 'l',
    ICODE_FIELD = 'n',
    ICODE_ARGUMENT = 'p',
    ICODE_IF_NOT_ZERO = 't',
    ICODE_ADD_TO_ADDRESS = 'u',
    ICODE_START = '{',
    ICODE_FINISH = '}',
    ICODE_COMPARE_VALUE_UNSIGNED =
        0xA2, /* these two have a condition after them, and make 1 or 0 */
    ICODE_COMPARE_VALUE = 0xC3,
    ICODE_DIVIDE_UNSIGNED = 0xAF,
    ICODE_COMPARE_UNSIGNED = 0xBF,
    ICODE_ADDRESS = 0xC1,
    ICODE_COPY = 0xC4,  /* the item on the top again */
    ICODE_VALUE = 0xC5, /* what the item on the top is now, even if it changes later */
    ICODE_FORMAT = 0xC6,
    ICODE_REMAINDER = 0xCE,
    ICODE_DROP = 0xD0,
    ICODE_SWAP = 0xD3,
    ICODE_TO_WORD = 0xD4,
    ICODE_FOLLOW = 0xD6, /* a pointer to a type */
    ICODE_TO_REAL = 0xD8,
    ICODE_FIX_PLACE = 0xE5, /* the item stays where it is now, even if a pointer to it changes */
    ICODE_CALL_VALUE = 0xE7,
    ICODE_ELEMENTS = 0xEF,  /* the type of what is filled next */
    ICODE_PROCEDURE = 0xF0, /* makes a pointer into a procedure */
    ICODE_SIZE = 0xFA,
    ICODE_REMAINDER_UNSIGNED = 0xFC,
};

struct icode_text {
    const uint8_t *bytes;
    uint32_t length;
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
