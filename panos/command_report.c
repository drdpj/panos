/* Command: reports of errors. From Panos 1.40, module 39 (1161F to 117A3, and 12F53). */
#include "command_private.h"
#include "io.h"

struct command_state command_state;

enum {
    LINE_FEED = 10,
    HIGHEST_NUMBER = -511, /* an error from here to -1 is only a number, without a message */
    INFORMATION_SHIFT =
        28, /* error.c says what is there. 0 is for an error that has been reported */
    INFORMATION_BITS = 7,
};

/* ---- Writing ---- */

/* These say nothing if they fail. DIFFERENT: if there is no error stream, the original uses the
   error for that as if it were a stream. Acorn: 1161F */
static void put_char(char c)
{
    result_t stream = IO_ErrorStream();

    if (stream >= 0) {
        (void)IO_SWriteByte((stream_t)stream, (uint8_t)c);
    }
}

/* Acorn: 11632 */
void Command_Put(const char *text, uint32_t count)
{
    uint32_t done;
    result_t stream = IO_ErrorStream();

    if (stream >= 0) {
        (void)IO_SBlockWrite(&done, (stream_t)stream, String_LengthC(text, count), text);
    }
}

/* Acorn: 11653 */
void Command_PutLine(const char *text, uint32_t count)
{
    Command_Put(text, count);
    put_char(LINE_FEED);
}

/* Acorn: 116A9 */
static void put_number(uint32_t number)
{
    char digits[11];
    uint32_t start = sizeof digits;

    do {
        start--;
        digits[start] = (char)('0' + (number % 10));
        number /= 10;
    } while (number != 0);
    for (; start < sizeof digits; start++) {
        put_char(digits[start]);
    }
}

/* ---- Errors ---- */

/* Acorn: 11668, 1167E */
result_t Command_Error(uint32_t code, const char *text, uint32_t count)
{
    return Error_WithText(FACILITY_COMMAND, code, text, count);
}

static void put_message(result_t error)
{
    char facility[21];
    char interface[21];
    char message[80];
    uint32_t length;

    (void)Error_GetErrorMessage(facility, sizeof facility, &length, interface, sizeof interface,
                                &length, message, sizeof message, &length, error);
    COMMAND_PUT("+++ ");
    Command_PutLine(message, sizeof message);
    COMMAND_PUT("+++ Detected by module ");
    Command_Put(facility, sizeof facility);
}

/* Writes the message of an error, unless that has been done already. Returns the error, changed to
   say that it has. Acorn: 116E5 */
static result_t report(result_t error)
{
    const uint32_t bits = (uint32_t)INFORMATION_BITS << INFORMATION_SHIFT;

    if (error >= 0 || ((uint32_t)error & bits) == 0) {
        return error;
    }
    if (error < HIGHEST_NUMBER) {
        put_message(error);
    } else {
        COMMAND_PUT("+++ Error -");
        put_number(0u - (uint32_t)error);
    }
    /* Writing no characters isn't the same as writing nothing: a console stream then takes this for
       the start of a line, which matters for tabs. */
    COMMAND_PUT_LINE("");
    return (result_t)((uint32_t)error & ~bits);
}

bool Command_Ok(void)
{
    return command_state.result >= 0;
}

/* Reports an error, and makes it the result of the line. If there was one already, the lower number
   is kept. Acorn: 11694 */
void Command_Check(result_t result)
{
    if (result < command_state.result) {
        command_state.result = report(result);
    }
}

/* The same without a report. Acorn: 11969 */
void Command_CheckQuietly(result_t result)
{
    if (result < command_state.result) {
        command_state.result = result;
    }
}

/* Puts a result in the global string that is for it. Acorn: 12F53 */
void Command_SetResultCode(result_t result)
{
    static const char name[] = "CLI$ResultCode";
    char text[11];
    uint32_t length;

    if (Convert_CardinalToString(text, sizeof text, &length, (uint32_t)result, 16) >= 0) {
        (void)GlobalString_SetGlobalString(name, sizeof name - 1, text, sizeof text);
    }
}
