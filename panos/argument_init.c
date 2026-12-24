/* DecodeArg: the arguments that every program has. From Panos 1.40, module 35 (100B7 to 1037A). */
#include "decode_private.h"
#include "handler_private.h"
#include "io.h"
#include "program.h"
#include "programs.h"

/* Writes a message to the error stream, after the program's name. Acorn: 100B7 */
static void write_message(const char *text, uint32_t count)
{
    char name[DECODE_BUFFER_SIZE];

    if (!ErrorOutput_Start()) {
        return;
    }
    (void)Program_FileName(name, sizeof name);
    ErrorOutput_Text(name, sizeof name);
    ErrorOutput_Text(": ", 2);
    ErrorOutput_Text(text, count);
    ErrorOutput_Line();
}

/* Adds more keys to a key string. */
static void add_keys(address_t *keys, const char *more)
{
    address_t joined = Decode_Keep(String_ConcatSC(Decode_Text(*keys), more, String_LengthS(more)));

    Decode_DisposeString(keys);
    *keys = joined;
}

/* Works out the arguments of the program that is running, with its own keys and the usual ones. */
static result_t decode(address_t *arguments, const char *keys, uint32_t key_count, bool with_input,
                       bool with_output)
{
    char text[DECODE_BUFFER_SIZE];
    address_t all = Decode_Keep(String_CopyCS(keys, key_count));

    add_keys(&all, " ERRor/K[Error:] CONTrol/K[Control:]");
    add_keys(&all, " Abandon/S Confirm/S Force/S Verbose=Verbosity/K/N/C[3]");
    if (with_input) {
        add_keys(&all, " INput=FROM[Input:]");
    }
    if (with_output) {
        add_keys(&all, " OUTput=TO/K[Output:]");
    }
    add_keys(&all, " IDentify/S HELP/S");
    (void)Program_Arguments(text, sizeof text);
    result_t result =
        DecodeArg_DecodeInit(arguments, Decode_Text(all), ANY_COUNT, text, sizeof text);
    Decode_DisposeString(&all);
    return result;
}

/* ---- Streams ---- */

/* A stream that the user can choose. */
struct choice {
    const char *name; /* of the argument */
    result_t (*open)(const char *name, uint32_t count);
    result_t (*use)(stream_t stream);
    const char *complaint;
};

/* Opens the stream that an argument names, and has Panos use it. */
static result_t choose(const struct choice *choice, address_t arguments)
{
    char name[DECODE_BUFFER_SIZE];
    uint32_t length;
    result_t result = DecodeArg_GetStringArg(name, sizeof name, &length, choice->name,
                                             String_LengthS(choice->name), 1, arguments);

    if (result < 0) {
        return result;
    }
    result = choice->open(name, sizeof name);
    if (result >= 0) {
        result = choice->use((stream_t)result);
    }
    if (result < 0) {
        write_message(choice->complaint, String_LengthS(choice->complaint));
    }
    return result;
}

/* Those for errors and control come first, as they are wanted for what is said next. */
static result_t choose_first(address_t arguments)
{
    static const struct choice error = {
        "Error",
        IO_FindOutput,
        IO_SetErrorStream,
        "can't set error stream",
    };
    static const struct choice control = {
        "Control",
        IO_FindInput,
        IO_SetControlStream,
        "can't set control stream",
    };
    result_t result = choose(&error, arguments);

    return result < 0 ? result : choose(&control, arguments);
}

static result_t choose_others(address_t arguments, bool with_input, bool with_output)
{
    static const struct choice input = {
        "Input",
        IO_FindInput,
        IO_SelectInput,
        "can't select input stream",
    };
    static const struct choice output = {
        "Output",
        IO_FindOutput,
        IO_SelectOutput,
        "can't select output stream",
    };
    result_t result = with_input ? choose(&input, arguments) : 0;

    if (result < 0 || !with_output) {
        return result;
    }
    return choose(&output, arguments);
}

/* ---- For programs ---- */

/* Works out the program's arguments, and does what the usual ones say. For help, calls the
   program's procedure "help" with the error stream as the output, and ends the program. "identity"
   is written if the user wants to know which version it is.

   DIFFERENT: if DecodeInit fails, the original goes on with an address that may be anything. Here
   it is NIL. Acorn: 10103 */
result_t DecodeArg_ArgumentInit(address_t *arguments, const char *keys, uint32_t key_count,
                                bool with_input, bool with_output, const char *identity,
                                uint32_t identity_count, address_t help)
{
    result_t result = decode(arguments, keys, key_count, with_input, with_output);

    if (result >= 0) {
        result = choose_first(*arguments);
    } else {
        *arguments = NIL;
    }
    bool wants_help = Program_HelpRequired(*arguments, result);
    if (Program_IdentifyRequired(*arguments, result)) {
        write_message(identity, identity_count);
    }
    if (wants_help) {
        (void)IO_SelectOutput((stream_t)IO_ErrorStream());
        program_runner->call_procedure(help);
        Program_Stop(0);
    }
    return result < 0 ? result : choose_others(*arguments, with_input, with_output);
}
