/* Writing to the error stream, for reports of errors. From Panos 1.40, module 33 (0DB00 to 0DBD4).
   The names are ours. If writing fails, nothing is said, as there is nowhere to say it. */
#include "handler_private.h"
#include "io.h"

enum {
    LONGEST_NUMBER = 8,
};

static stream_t output;

/* Finds the stream. Returns false if there is none, and then nothing should be written.
   Acorn: 0DB00 */
bool ErrorOutput_Start(void)
{
    result_t stream = IO_ErrorStream();

    if (stream < 0) {
        return false;
    }
    output = (stream_t)stream;
    return true;
}

/* Acorn: 0DB18 */
void ErrorOutput_Char(char c)
{
    (void)IO_SWriteByte(output, (uint8_t)c);
}

/* Acorn: 0DB2B */
void ErrorOutput_Text(const char *text, uint32_t count)
{
    uint32_t done;

    (void)IO_SBlockWrite(&done, output, String_LengthC(text, count), text);
}

/* Writes a number in hexadecimal. If "digits" is 0, writes as many as it needs. Acorn: 0DB4A */
void ErrorOutput_Hex(uint32_t number, uint32_t digits)
{
    if (digits == 0) {
        digits = 1;
        while (digits < LONGEST_NUMBER && number >> (4 * digits) != 0) {
            digits++;
        }
    }
    if (digits > LONGEST_NUMBER) {
        digits = LONGEST_NUMBER;
    }
    for (uint32_t i = digits; i > 0; i--) {
        ErrorOutput_Char("0123456789ABCDEF"[number >> (4 * (i - 1)) & 15]);
    }
}

/* The same, as Panos writes hexadecimal numbers: "16_1F". Acorn: 0DBB1 */
void ErrorOutput_Number(uint32_t number, uint32_t digits)
{
    ERROR_OUTPUT("16_");
    ErrorOutput_Hex(number, digits);
}

/* Acorn: 0DBC8 */
void ErrorOutput_Line(void)
{
    ErrorOutput_Char('\n');
}
