/* The prompt's commands that try out DecodeArg. prompt.c lists them. */
#include "../panos/machine.h"
#include "../panos/program.h"
#include "../panos/decode_private.h"
#include "programs.h"
#include "prompt.h"

enum {
    LINE_SIZE = 512,
};

static void put_value(const char *name, uint32_t index, uint32_t type, address_t arguments)
{
    const uint32_t count = String_LengthS(name);
    char text[DECODE_BUFFER_SIZE + 1];
    uint32_t length;
    uint32_t number = 0;
    result_t result;

    switch (type) {
    case ARGUMENT_INTEGER:
        result = DecodeArg_GetIntegerArg((int32_t *)&number, name, count, index, arguments);
        (void)Convert_IntegerToString(text, sizeof text, &length, (int32_t)number, 10);
        break;
    case ARGUMENT_CARDINAL:
        result = DecodeArg_GetCardinalArg(&number, name, count, index, arguments);
        (void)Convert_CardinalToString(text, sizeof text, &length, number, 10);
        break;
    case ARGUMENT_BOOLEAN:
        result = DecodeArg_GetBooleanArg(&number, name, count, index, arguments);
        (void)Convert_BooleanToString(text, sizeof text, &length, number);
        break;
    default:
        result = DecodeArg_GetStringArg(text, sizeof text, &length, name, count, index, arguments);
        break;
    }
    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    prompt_put("  ");
    prompt_put(text);
    prompt_put("\n");
}

/* Shows an argument: its names, whether its name was given, and each of its values. */
static void put_argument(const struct keyword *keyword, address_t arguments)
{
    const char *names = Decode_Text(keyword->names);
    char name[DECODE_NAME_COUNT + 1];
    uint32_t end = 0;
    uint32_t quantity;

    (void)String_FindS(names, '=', &end);
    String_CopyCC(names, end, name, sizeof name);
    prompt_put(names);
    if (keyword->present != 0) {
        prompt_put(keyword->state != 0 ? ": on" : ": off");
    }
    prompt_put("\n");
    if (DecodeArg_GetNumberOfValues(&quantity, name, end, arguments) < 0) {
        return;
    }
    for (uint32_t i = 1; i <= quantity; i++) {
        put_value(name, i, keyword->type, arguments);
    }
}

static void show_help(void)
{
    static const char help[] = "Give the arguments of a program after a ';'\n";

    prompt_put(help);
}

/* The argument is a key string, a ';', and what a user might type after the name of a program with
   those keys. Shows the arguments that the program would get. */
void command_args(const char *argument)
{
    static struct program program = {.file_name = "args", .file_name_length = 4};
    static const char identity[] = "a command that shows arguments";
    char keys[LINE_SIZE];
    uint32_t end = 0;
    address_t arguments;

    if (!String_FindS(argument, ';', &end)) {
        prompt_put("What arguments? They come after a ';'\n");
        return;
    }
    String_CopyCC(argument, end, keys, sizeof keys);
    program.arguments = argument + end + 1;
    program.arguments_length = String_LengthS(program.arguments);
    program_running = &program;
    result_t result =
        DecodeArg_ArgumentInit(&arguments, keys, sizeof keys, true, true, identity,
                               sizeof identity - 1, programs_declare_procedure(show_help));
    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    const struct decoded *decoded = AT(arguments);
    for (address_t i = decoded->keywords; i != NIL; i = Decode_Keyword(i)->next) {
        put_argument(Decode_Keyword(i), arguments);
    }
    DecodeArg_XDecodeEnd(arguments);
}

/* Shows a text, with the value of a global string in place of each "<name>". */
void command_echo(const char *argument)
{
    char text[LINE_SIZE];
    uint32_t length;
    result_t result = DecodeArg_Substitute(text, sizeof text - 1, &length, argument,
                                           String_LengthS(argument) + 1, NIL);

    if (result < 0) {
        prompt_put_error(result);
        return;
    }
    text[length] = 0;
    prompt_put(text);
    prompt_put("\n");
}
