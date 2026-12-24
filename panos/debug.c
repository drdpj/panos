/* Debug: messages for when the rest of Panos can't be trusted. From Panos 1.40, module 13 (02C50
   to 030EB) and module 12 (02BD0 to 02C4F). The names are those of 0.12, except where noted.

   Not here: the call that waits for the Tube to empty (02EBC), as a PC has no Tube, and the list
   of procedures that the original's Panic prints (030EC). */
#include "machine.h"

/* For a message that is a literal: the text and its length. */
#define TEXT(literal) (literal), sizeof(literal) - 1

/* Where messages go. */
static void (*output)(uint8_t c) = Machine_WriteChar;

/* Sends messages to another procedure. The name is ours. Acorn: 030D0 */
void Debug_SetOutput(void (*procedure)(uint8_t c))
{
    output = procedure;
}

/* Acorn: 02C9D */
void Debug_Writeln(void)
{
    output('\r');
    output('\n');
}

/* ---- Strings ---- */

/* The value of a hexadecimal digit, or -1 if it isn't one. Acorn: 02CB4 */
static int digit_value(uint8_t c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

/* Writes the character for "*Xhh". If the digits are wrong, writes the code itself. Acorn: 02D0E */
static void write_hex_code(uint8_t first, uint8_t second)
{
    int high = digit_value(first);
    int low = digit_value(second);

    if (high < 0 || low < 0) {
        output('*');
        output('X');
        output(first);
        output(second);
    } else {
        output((uint8_t)((high * 16) + low));
    }
}

/* Writes what a '*' and one letter stand for. */
static void write_code(uint8_t letter)
{
    switch (letter) {
    case 'N':
    case 'n':
        Debug_Writeln();
        break;
    case 'S':
    case 's':
        output(' ');
        break;
    case 'C':
    case 'c':
    case 'R':
    case 'r':
        output('\r');
        break;
    case 'T':
    case 't':
        output(' ');
        output(' ');
        output(' ');
        break;
    case 'P':
    case 'p':
        output('\f');
        break;
    /* FAULT: these two are the wrong way round. Each should write itself. */
    case '"':
        output('\'');
        break;
    case '\'':
        output('"');
        break;
    default:
        output('*');
        output(letter);
        break;
    }
}

/* Writes a string, in which a '*' begins a code:
     *N new line    *S space    *C or *R return    *T three spaces    *P new page
     *Xhh the character with that hexadecimal code
   A '*' at the very end is only a '*'. Acorn: 02E8C, 02D60 */
void Debug_WriteS(const char *s, uint32_t count)
{
    uint32_t length = String_LengthC(s, count);
    uint32_t i = 0;

    while (i < length) {
        uint8_t c = (uint8_t)s[i];
        i++;
        if (c != '*' || i == length) {
            output(c);
            continue;
        }

        uint8_t letter = (uint8_t)s[i];
        i++;
        if (letter != 'X' && letter != 'x') {
            write_code(letter);
        } else if (i + 1 < length) {
            write_hex_code((uint8_t)s[i], (uint8_t)s[i + 1]);
            i += 2;
        } else {
            output('X');
        }
    }
}

/* ---- Numbers ---- */

/* Writes a number, filled out on the left to at least "width" characters. If "pad" is '-', it is
   filled with spaces and then a minus sign. Acorn: 02F99 */
static void write_number(uint32_t number, uint32_t base, int32_t width, uint8_t pad)
{
    /* Find the digits, the last one first. 32 bits need at most 10 digits in base 10. */
    char digits[10];
    int32_t digit_count = 0;

    do {
        digits[digit_count] = "0123456789ABCDEF"[number % base];
        digit_count++;
        number /= base;
    } while (number != 0);

    bool negative = pad == '-';
    int32_t filled = digit_count + (negative ? 1 : 0);
    for (; filled < width; filled++) {
        output(negative ? ' ' : pad);
    }
    if (negative) {
        output('-');
    }
    while (digit_count > 0) {
        digit_count--;
        output((uint8_t)digits[digit_count]);
    }
}

/* Acorn: 03025 */
void Debug_WriteHex(uint32_t number, int32_t width)
{
    write_number(number, 16, width, '0');
}

/* Acorn: 0303C */
void Debug_WriteInt(int32_t number, int32_t width)
{
    if (number < 0) {
        write_number(0u - (uint32_t)number, 10, width, '-');
    } else {
        write_number((uint32_t)number, 10, width, ' ');
    }
}

/* ---- Giving up ---- */

/* Writes a message on the screen and stops Panos. Acorn: 02BD0 */
void Debug_Panic(const char *message, uint32_t count)
{
    output = Machine_WriteChar;
    Debug_WriteS(TEXT("*N*N*X07Panic: "));
    Debug_WriteS(message, count);
    Debug_WriteS(TEXT("*N"));
    Machine_Stop();
}

/* The same, for a module that can't start. The name is ours. Acorn: 02BFD */
void Debug_InitialisationFails(const char *module, uint32_t module_count, const char *cause,
                               uint32_t cause_count)
{
    output = Machine_WriteChar;
    Debug_WriteS(TEXT("*N*N*X07Panos initialisation fails"));
    Debug_WriteS(TEXT("*NFailing module: "));
    Debug_WriteS(module, module_count);
    Debug_WriteS(TEXT("*NCause:          "));
    Debug_WriteS(cause, cause_count);
    Debug_WriteS(TEXT("*N"));
    Machine_Stop();
}
