/* Command: aliases. From Panos 1.40, module 39 (12B39). */
#include "command_private.h"
#include "decode_arg.h"
#include "program.h"

enum {
    MOST_ALIASES = 11, /* one after another */
    SHOWN_VERBOSITY = 10,
    KEY_LENGTH = 5, /* of ".Key " */
};

/* Finds what a name stands for. Sets *length, and returns false if it isn't an alias. */
static bool find_alias(const char *name, uint32_t count, char *value, uint32_t *length)
{
    static const char prefix[] = "Alias$";
    char alias[LINE_COUNT];

    String_ConcatCC(prefix, sizeof prefix - 1, name, count, alias, sizeof alias);
    return GlobalString_GetGlobalString(value, LINE_COUNT, length, alias, sizeof alias) >= 0;
}

/* Does an alias begin with ".Key"?
   FAULT: what comes after the first word is put in "name", which is still wanted. If the new line
   turns out to be empty, that is then taken for the name of the command. */
static bool has_keys(const char *value, char *name, uint32_t name_count)
{
    char first[LINE_COUNT];

    return value[0] == '.' &&
           /* NOLINTNEXTLINE(readability-suspicious-call-argument): it is as the FAULT says */
           Command_Divide(value, LINE_COUNT, first, sizeof first, name, name_count) &&
           String_EqualNoCaseCC(".Key", 4, first, sizeof first);
}

/* Makes the new line of an alias such as ".Key From/A,To/A ~ copy <From> <To>". What is in front of
   the '~' is a key string for the arguments, and what comes after it is the line. */
static result_t apply_keys(char *value, uint32_t length, const char *name, const char *arguments,
                           uint32_t count)
{
    char line[LINE_COUNT];
    address_t decoded = NIL;
    uint32_t tilde = 0;

    if (!String_FindC(value, LINE_COUNT, '~', &tilde)) {
        return Command_Error(COMMAND_ALIAS_NO_TILDE, name, COMMAND_NAME_COUNT);
    }
    String_ExtractCC(value, LINE_COUNT, tilde + 1, length, line, sizeof line);
    String_ExtractCC(value, LINE_COUNT, KEY_LENGTH, tilde, value, LINE_COUNT);
    Command_Check(DecodeArg_DecodeInit(&decoded, value, LINE_COUNT, arguments, count));
    Command_Check(DecodeArg_Substitute(value, LINE_COUNT, &length, line, sizeof line, decoded));
    Command_Check(DecodeArg_DecodeEnd(decoded));
    return 0;
}

/* Replaces the name of a command with what it is an alias for, and its arguments with the new ones,
   until it isn't an alias. A name that has been replaced already isn't replaced again, so that
   "Alias$dir" can use "dir" itself. If the arguments don't suit the key string of an alias, that is
   reported, and command_state.result says so. Acorn: 12B39 */
result_t Command_ExpandAliases(char *name, uint32_t name_count, char *arguments, uint32_t count)
{
    char names[MOST_ALIASES][COMMAND_NAME_COUNT + 1];
    char value[LINE_COUNT + 1];
    uint32_t length;

    for (uint32_t i = 0; i < MOST_ALIASES; i++) {
        String_CopyCC(name, name_count, names[i], COMMAND_NAME_COUNT);
        for (uint32_t j = 0; j < i; j++) {
            if (String_EqualNoCaseCC(name, name_count, names[j], COMMAND_NAME_COUNT)) {
                return 0;
            }
        }
        if (!find_alias(name, name_count, value, &length)) {
            return 0;
        }
        if (has_keys(value, name, name_count)) {
            result_t result = apply_keys(value, length, names[i], arguments, count);

            if (result < 0) {
                return result;
            }
        } else {
            value[length] = ' ';
            value[length + 1] = 0;
            String_ConcatCC(value, LINE_COUNT, arguments, count, value, LINE_COUNT);
        }
        if (Program_VerbosityRequired(command_state.arguments) >= SHOWN_VERBOSITY) {
            COMMAND_PUT("Aliased => ");
            Command_PutLine(value, LINE_COUNT);
        }
        (void)Command_Divide(value, LINE_COUNT, name, name_count, arguments, count);
    }
    return Command_Error(COMMAND_ALIAS_TOO_DEEP, names[0], COMMAND_NAME_COUNT);
}
