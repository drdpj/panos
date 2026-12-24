/* Command: Panos's prompt, and command files. From Panos 1.40, module 39 (1160C to 1319F).

   This file has what obeys a line, and lines one after another. The others are:
     command_line.c      reads lines, and takes them apart
     command_alias.c     replaces aliases
     command_built_in.c  the commands that are built in. The larger ones are in command_settings.c,
                         command_echo.c and command_cache.c
     command_file.c      command files
     command_report.c    reports of errors
     command_start.c     what happens before the first line */
#include "command_private.h"
#include "decode_arg.h"
#include "program.h"

/* Does a line have something to replace, or a '\' to take out? */
static bool needs_substitution(const char *line, uint32_t count)
{
    uint32_t bracket = 0;
    uint32_t backslash = 0;

    return String_FindC(line, count, '<', &bracket) || String_FindC(line, count, '\\', &backslash);
}

/* ---- One line ---- */

/* Copies a line, with the values of global strings and arguments in place of "<name>". If that
   can't be done, copies it as it is, and returns the error, unless the line is only a remark. */
static result_t substitute(const char *line, uint32_t count, char *expanded, uint32_t *length)
{
    char remark[LINE_COUNT + 1];
    result_t result = 0;

    *length = String_LengthC(line, count);
    if (*length != 0 && needs_substitution(line, count)) {
        uint32_t new_length;

        result = DecodeArg_Substitute(expanded, LINE_COUNT, &new_length, line, count,
                                      command_state.arguments);
        if (result >= 0) {
            *length = new_length;
            return 0;
        }
    }
    String_CopyCC(line, count, expanded, LINE_COUNT);
    if (result < 0) {
        String_CopyCC(line, count, remark, LINE_COUNT);
        remark[LINE_COUNT] = 0;
        result = Command_TakeWord(".", false, remark, LINE_COUNT) ? 0 : result;
    }
    return result;
}

/* Shows a line of a command file. Returns false for one that begins with ".Help", which isn't shown
   or obeyed. */
static bool show_line(char *line)
{
    if (Command_TakeWord(".Help", false, line, LINE_COUNT)) {
        return false;
    }
    Command_PutLine(line, LINE_COUNT);
    return true;
}

/* Runs a program from the path. While it runs, the user can type to it. */
static void execute(const char *file, const char *name, const char *arguments)
{
    const struct command_state before = command_state;
    result_t ended = 0;

    command_state.interactive = true;
    Command_Check(
        Program_Execute(&ended, file, LINE_COUNT, name, COMMAND_NAME_COUNT, arguments, LINE_COUNT));
    if (Command_Ok()) {
        Command_Check(ended);
    }
    command_state.interactive = before.interactive;
    command_state.finished = before.finished;
}

/* Obeys a command, which can be built in, an alias or a program. */
static void obey_command(char *command, char *arguments)
{
    char name[COMMAND_NAME_COUNT];

    if (command[0] != '.') {
        String_CopyCC(command, LINE_COUNT, name, sizeof name);
        Command_Check(Command_ExpandAliases(command, LINE_COUNT, arguments, LINE_COUNT));
        if (!Command_Ok()) {
            return;
        }
        if (command[0] != '.') {
            execute(command, name, arguments);
            return;
        }
    }
    Command_BuiltIn(command, LINE_COUNT, arguments, LINE_COUNT);
}

/* Obeys a line. In a command file it must begin with a '$'. A report of an error is written, and
   the result is put in CLI$ResultCode too. FAULT: an error in "<name>" is reported only for a line
   of a command file that is shown. If it isn't, or the user is typing, the line is obeyed with
   "<name>" as it is. Acorn: 12D3C */
result_t Command_InterpretString(const char *line, uint32_t count)
{
    char expanded[LINE_COUNT];
    char command[LINE_COUNT];
    char arguments[LINE_COUNT];
    uint32_t length;

    command_state.result = 0;
    result_t result = substitute(line, count, expanded, &length);
    if (!command_state.interactive && Command_IsShown()) {
        if (show_line(expanded)) {
            Command_Check(result);
        } else {
            length = 0;
        }
    }
    if (length == 0) {
        return command_state.result;
    }
    if (!command_state.interactive) {
        if (expanded[0] != '$') {
            command_state.finished = true;
            return Command_Error(COMMAND_NO_DOLLAR, "", 1);
        }
        expanded[0] = ' ';
    }
    if (Command_Ok() && Command_Divide(expanded, sizeof expanded, command, sizeof command,
                                       arguments, sizeof arguments)) {
        if (String_LengthC(command, sizeof command) > LONGEST_COMMAND_NAME) {
            return Command_Error(COMMAND_NAME_TOO_LONG, "", 1);
        }
        obey_command(command, arguments);
    }
    Command_SetResultCode(command_state.result);
    return command_state.result;
}

/* ---- Many lines ---- */

/* Writes the prompt, from CLI$Prompt. That can have "<name>" in it. */
static void put_prompt(void)
{
    static const char name[] = "CLI$Prompt";
    char prompt[LINE_COUNT];
    uint32_t length;

    if (GlobalString_GetGlobalString(prompt, sizeof prompt, &length, name, sizeof name - 1) < 0) {
        return;
    }
    if (needs_substitution(prompt, sizeof prompt)) {
        (void)DecodeArg_Substitute(prompt, sizeof prompt, &length, prompt, sizeof prompt, NIL);
    }
    Command_Put(prompt, sizeof prompt);
}

/* Does the result of a line end the command file? Its own argument "Abandon" can say so, or else
   CLI$Stop does. When the user is typing, nothing does. */
static bool is_stopped(void)
{
    static const char name[] = "Abandon";
    const uint32_t count = sizeof name - 1;
    uint32_t present = 0;

    if (Command_Ok() || command_state.interactive) {
        return false;
    }
    if (DecodeArg_GetPresence(&present, name, count, command_state.arguments) >= 0 &&
        present != 0) {
        return DecodeArg_XGetStateArg(name, count, command_state.arguments) != 0;
    }
    return Command_IsStoppedBy(command_state.result);
}

/* Reads lines from the input and obeys them, until the end of a file, an error that stops it, or
   ".quit". Returns the result of the last one. Acorn: 11C99 */
result_t Command_InterpretCommands(void)
{
    char line[LINE_COUNT];

    command_state.finished = false;
    do {
        command_state.result = 0;
        Error_ClearErrorInformationCache();
        if (command_state.interactive) {
            put_prompt();
        }
        Command_Check(Command_ReadLine(line, sizeof line));
        if (!Command_Ok()) {
            Command_SetResultCode(command_state.result);
        } else if (!command_state.finished) {
            Command_Check(Command_InterpretString(line, sizeof line));
        }
    } while (!command_state.finished && !is_stopped());
    return command_state.result;
}

/* ---- The same, but an error is signalled and not returned ---- */

/* Acorn: 12F93 */
result_t Command_XInterpretString(const char *line, uint32_t count)
{
    result_t result = Command_InterpretString(line, count);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
    return result;
}

/* Acorn: 12FAF */
result_t Command_XInterpretCommands(void)
{
    result_t result = Command_InterpretCommands();

    if (result < 0) {
        Handler_SystemSignal(command_state.result, 0);
    }
    return result;
}
