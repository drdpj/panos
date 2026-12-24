/* Command: the built-in command ".echo". From Panos 1.40, module 39 (122AE to 12513). */
#include "command_private.h"
#include "decode_arg.h"
#include "io.h"

enum {
    LINE_FEED = 10,
    RETURN = 13,
    MOST_CHARACTERS = 256,
    OUTPUT_NAME_COUNT = 80,
};

/* What to write. */
struct echo {
    address_t arguments;
    uint32_t line_count;
    uint32_t character_count; /* given by their codes, before the lines */
    uint32_t end_last;        /* does the last line have an end too? */
    uint32_t with_return;     /* what the end of a line has */
    uint32_t with_line_feed;
    stream_t output;
};

/* ---- Arguments ---- */

static uint32_t count_values(const char *name, address_t arguments)
{
    uint32_t number = 0;

    if (Command_Ok()) {
        Command_Check(DecodeArg_GetNumberOfValues(&number, name, String_LengthS(name), arguments));
    }
    return number;
}

/* The state of an argument, or "otherwise" if it wasn't given. */
static uint32_t state_of(const char *name, uint32_t otherwise, address_t arguments)
{
    const uint32_t count = String_LengthS(name);
    uint32_t value = 0;

    if (!Command_Ok()) {
        return otherwise;
    }
    Command_Check(DecodeArg_GetPresence(&value, name, count, arguments));
    if (!Command_Ok() || value == 0) {
        return otherwise;
    }
    Command_Check(DecodeArg_GetStateArg(&value, name, count, arguments));
    return value;
}

/* Opens the stream to write to, which can be "output:" itself. */
static stream_t open_output(address_t arguments)
{
    char name[OUTPUT_NAME_COUNT + 1] = "";
    uint32_t length;
    result_t stream = 0;

    if (Command_Ok()) {
        Command_Check(
            DecodeArg_GetStringArg(name, OUTPUT_NAME_COUNT, &length, "TO", 2, 1, arguments));
    }
    if (Command_Ok()) {
        stream = IO_FindOutput(name, OUTPUT_NAME_COUNT);
        Command_Check(stream);
    }
    return (stream_t)stream;
}

/* ---- Writing ---- */

/* The codes are all worked out before any is written. */
static void write_characters(const struct echo *echo)
{
    uint8_t characters[MOST_CHARACTERS] = {0};
    uint32_t code = 0;

    for (uint32_t i = 0; i < echo->character_count && Command_Ok(); i++) {
        Command_Check(DecodeArg_GetCardinalArg(&code, "Chars", 5, i + 1, echo->arguments));
        characters[i] = (uint8_t)code;
    }
    for (uint32_t i = 0; i < echo->character_count && Command_Ok(); i++) {
        Command_Check(IO_SWriteByte(echo->output, characters[i]));
    }
}

static void write_end(const struct echo *echo)
{
    if (echo->with_return != 0) {
        Command_Check(IO_SWriteByte(echo->output, RETURN));
    }
    if (Command_Ok() && echo->with_line_feed != 0) {
        Command_Check(IO_SWriteByte(echo->output, LINE_FEED));
    }
}

static void write_lines(const struct echo *echo)
{
    char line[MOST_CHARACTERS];
    uint32_t length = 0;
    uint32_t done;

    for (uint32_t i = 1; i <= echo->line_count && Command_Ok(); i++) {
        Command_Check(
            DecodeArg_GetStringArg(line, sizeof line, &length, "Line", 4, i, echo->arguments));
        if (Command_Ok()) {
            Command_Check(IO_SBlockWrite(&done, echo->output, length, line));
        }
        if (Command_Ok() && (i < echo->line_count || echo->end_last != 0)) {
            write_end(echo);
        }
    }
}

/* ---- The command ---- */

/* Writes its arguments, each as a line. If they make no sense as arguments, writes the whole text
   to the error stream as it is. Acorn: 122AE */
void Command_Echo(const char *arguments, uint32_t count)
{
    static const char keys[] = "NL=Line/L/? Chars/K/C/? TERMinate/S CR/S LF/S TO=OUTput/K[OUTPUT:]";
    struct echo echo;

    if (DecodeArg_DecodeInit(&echo.arguments, keys, sizeof keys - 1, arguments, count) < 0) {
        Command_PutLine(arguments, count);
        return;
    }
    echo.line_count = count_values("Line", echo.arguments);
    echo.end_last = state_of("TERMinate", 1, echo.arguments);
    echo.with_return = state_of("CR", 0, echo.arguments);
    echo.with_line_feed = state_of("LF", 1, echo.arguments);
    echo.character_count = count_values("Chars", echo.arguments);
    if (echo.character_count > MOST_CHARACTERS) {
        echo.character_count = MOST_CHARACTERS;
    }
    echo.output = open_output(echo.arguments);
    if (Command_Ok()) {
        write_characters(&echo);
        write_lines(&echo);
        if ((result_t)echo.output != IO_OutputStream() &&
            (result_t)echo.output != IO_ErrorStream()) {
            Command_Check(IO_CloseStream(echo.output));
        }
    }
    Command_Check(DecodeArg_DecodeEnd(echo.arguments));
}
