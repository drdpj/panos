/* Command: the built-in commands for global strings and directories. From Panos 1.40, module 39
   (11E0A to 12016). */
#include "command_private.h"
#include "decode_arg.h"
#include "program_private.h"

enum {
    STRING_NAME_COUNT = 63, /* the longest name of a global string */
    CONTROL_NO_PATH = 3,    /* an error of FACILITY_CONTROL: CLI$Path isn't set */
};

static const char path_name[] = "CLI$Path";

/* ---- Arguments ---- */

/* Works out the arguments of a command. If they are wrong, reports that and returns false. */
bool Command_Decode(address_t *decoded, const char *keys, const char *arguments, uint32_t count)
{
    *decoded = NIL;
    Command_Check(DecodeArg_DecodeInit(decoded, keys, String_LengthS(keys), arguments, count));
    return Command_Ok();
}

/* Gets a string argument. If it is wrong, reports that and returns false. */
bool Command_GetArgument(char *value, uint32_t value_count, const char *name, address_t decoded)
{
    uint32_t length;

    Command_Check(DecodeArg_GetStringArg(value, value_count, &length, name, String_LengthS(name), 1,
                                         decoded));
    return Command_Ok();
}

/* ---- Global strings ---- */

/* Acorn: 11E0A */
void Command_Set(const char *arguments, uint32_t count)
{
    char name[STRING_NAME_COUNT];
    char value[LINE_COUNT];
    address_t decoded;

    if (!Command_Decode(&decoded, "Name/A,Value/A/L", arguments, count)) {
        return;
    }
    (void)Command_GetArgument(name, sizeof name, "Name", decoded);
    if (Command_GetArgument(value, sizeof value, "Value", decoded)) {
        Command_Check(GlobalString_SetGlobalString(name, sizeof name, value, sizeof value));
    }
    Command_Check(DecodeArg_DecodeEnd(decoded));
}

/* Acorn: 11E9F */
void Command_Delete(const char *arguments, uint32_t count)
{
    char name[STRING_NAME_COUNT];
    address_t decoded;

    if (!Command_Decode(&decoded, "Name/A", arguments, count)) {
        return;
    }
    if (Command_GetArgument(name, sizeof name, "Name", decoded)) {
        Command_Check(GlobalString_DeleteGlobalString(name, sizeof name));
    }
    Command_Check(DecodeArg_DecodeEnd(decoded));
}

/* ---- Directories ---- */

/* Acorn: 128B2 */
void Command_SetDirectory(const char *arguments, uint32_t count)
{
    Command_Check(File_SetWorkingDirectory(arguments, count));
}

/* Acorn: 11F0A */
void Command_ShowDirectory(const char *arguments, uint32_t count)
{
    char name[LINE_COUNT];
    uint32_t length;

    (void)arguments;
    (void)count;
    Command_Check(File_GetWorkingDirectory(name, sizeof name, &length));
    if (Command_Ok()) {
        Command_PutLine(name, sizeof name);
    }
}

/* Sets the directories where programs are looked for. Acorn: 11F8D */
void Command_SetPath(const char *arguments, uint32_t count)
{
    char path[LINE_COUNT];
    address_t decoded;

    if (!Command_Decode(&decoded, "Path/A/L", arguments, count)) {
        return;
    }
    if (Command_GetArgument(path, sizeof path, "Path", decoded)) {
        Command_Check(
            GlobalString_SetGlobalString(path_name, sizeof path_name - 1, path, sizeof path));
    }
    if (Command_Ok()) {
        Command_Check(Program_SetKnownCommandsPath(path, sizeof path));
    }
    Command_Check(DecodeArg_DecodeEnd(decoded));
}

/* The same, from the global string. Acorn: 11F3E */
void Command_UsePath(const char *arguments, uint32_t count)
{
    char path[LINE_COUNT];
    uint32_t length;

    (void)arguments;
    (void)count;
    if (GlobalString_GetGlobalString(path, sizeof path, &length, path_name, sizeof path_name - 1) <
        0) {
        Command_Check(Program_Error(CONTROL_NO_PATH, "", 1));
        return;
    }
    Command_Check(Program_SetKnownCommandsPath(path, sizeof path));
}
