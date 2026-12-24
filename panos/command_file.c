/* Command: command files. From Panos 1.40, module 39 (11830, and 1197A to 11C98). */
#include "command_private.h"
#include "decode_arg.h"
#include "handler.h"
#include "io.h"
#include "program_private.h"
#include "programs.h"
#include "utils.h"

enum {
    FILE_COUNT = 128,
    TITLE_COUNT = 128,
    FILE_LINE_COUNT = 256,
    USUAL_STOP = -64,
    CODE_BITS = 0x1FF, /* the part of an error that is only its code */
    SHOWN_VERBOSITY = 3,
};

/* ---- What the user wants ---- */

/* Are the lines of a command file shown? The file's own argument "Verbose" says so, or the global
   string CLI$Echo, or how much programs say. Acorn: 11B66 */
bool Command_IsShown(void)
{
    static const char argument[] = "Verbose";
    static const char echo[] = "CLI$Echo";
    const uint32_t count = sizeof argument - 1;
    const address_t arguments = command_state.arguments;
    char text[20];
    uint32_t length;
    uint32_t value = 0;

    if (DecodeArg_GetPresence(&value, argument, count, arguments) >= 0 && value != 0) {
        return DecodeArg_GetStateArg(&value, argument, count, arguments) >= 0 && value != 0;
    }
    if (GlobalString_GetGlobalString(text, sizeof text, &length, echo, sizeof echo - 1) >= 0) {
        return Convert_StringToBoolean(&value, text, sizeof text) >= 0 && value != 0;
    }
    return Program_VerbosityRequired(arguments) >= SHOWN_VERBOSITY;
}

/* The number in the global string CLI$Stop, which can be negative. Acorn: 11BF6 */
static result_t stop_code(void)
{
    static const char name[] = "CLI$Stop";
    char text[35];
    uint32_t length;
    int32_t integer;
    uint32_t cardinal;

    if (GlobalString_GetGlobalString(text, sizeof text, &length, name, sizeof name - 1) < 0) {
        return USUAL_STOP;
    }
    if (text[0] == '-') {
        return Convert_StringToInteger(&integer, text, sizeof text) >= 0 ? integer : USUAL_STOP;
    }
    return Convert_StringToCardinal(&cardinal, text, sizeof text) >= 0 ? (result_t)cardinal
                                                                       : USUAL_STOP;
}

/* Does this result stop a command file? Only the codes are compared, without the facility. With the
   usual CLI$Stop an error of Panos does, and so does a program's own from -512 to -64, but one from
   -63 to -1 doesn't. If CLI$Stop is 0, nothing does. Acorn: 11C5A */
bool Command_IsStoppedBy(result_t result)
{
    if (result >= 0) {
        return false;
    }
    result_t stop = stop_code();
    return stop != 0 && ((uint32_t)stop & CODE_BITS) >= ((uint32_t)result & CODE_BITS);
}

/* ---- Obeying ---- */

/* The help of a command file is in its lines that begin with ".Help". This is called if the user
   asks for it. Acorn: 11830 */
static void show_help(void)
{
    char line[LINE_COUNT];

    while (!command_state.finished && Command_ReadLine(line, sizeof line) >= 0) {
        if (Command_TakeWord(".Help", false, line, sizeof line)) {
            uint32_t length = String_LengthC(line, sizeof line);

            IO_XBlockWrite(length, line);
            IO_XWriteByte('\n');
        }
    }
    command_state.finished = false;
}

/* Reads the first line of a command file, and the second if the first is ".Identify" and a text,
   which becomes the title. */
static void read_first_line(char *line, char *title)
{
    static const char usual_title[] = "Command file";

    Command_CheckQuietly(Command_ReadLine(line, FILE_LINE_COUNT));
    if (Command_TakeWord(".Identify", true, line, FILE_LINE_COUNT)) {
        if (String_LengthC(line, FILE_LINE_COUNT) > TITLE_COUNT) {
            line[TITLE_COUNT] = 0;
        }
        String_CopyCC(line, FILE_LINE_COUNT, title, TITLE_COUNT);
        Command_CheckQuietly(Command_ReadLine(line, FILE_LINE_COUNT));
    } else {
        String_CopyCC(usual_title, sizeof usual_title, title, TITLE_COUNT);
    }
}

/* Works out the arguments of the file from its key string, if the first line has one. If it hasn't,
   the file can have any arguments, and the line is a command. */
static void start_file(char *line, const char *title)
{
    static const char any[] = "Arguments/L";
    const address_t help = program_runner->own_procedure(show_help);
    address_t arguments;

    if (Command_TakeWord(".key", true, line, FILE_LINE_COUNT)) {
        Command_CheckQuietly(DecodeArg_ArgumentInit(&arguments, line, FILE_LINE_COUNT, false, true,
                                                    title, TITLE_COUNT, help));
        command_state.arguments = arguments;
        return;
    }
    Command_CheckQuietly(DecodeArg_ArgumentInit(&arguments, any, sizeof any - 1, false, true, title,
                                                TITLE_COUNT, help));
    command_state.arguments = arguments;
    if (Command_Ok()) {
        Command_CheckQuietly(Command_InterpretString(line, FILE_LINE_COUNT));
    }
}

/* Obeys a command file. The result is that of the last line. Acorn: 1197A */
static result_t obey(const struct program_text *file)
{
    char name[FILE_COUNT];
    char title[TITLE_COUNT];
    char line[FILE_LINE_COUNT];

    Utils_AddExtension(file->text, file->count, "-cmd", name, sizeof name);
    command_state.interactive = false;
    command_state.result = 0;
    result_t stream = IO_FindInput(name, sizeof name);
    Command_CheckQuietly(stream);
    if (!Command_Ok()) {
        return command_state.result;
    }
    Command_CheckQuietly(IO_SelectInput((stream_t)stream));
    read_first_line(line, title);
    if (!Command_Ok()) {
        return command_state.result;
    }
    start_file(line, title);
    if (!Command_IsStoppedBy(command_state.result)) {
        command_state.result = Command_InterpretCommands();
    }
    if (Command_IsShown()) {
        COMMAND_PUT("[[[ End of command file '");
        Command_Put(file->text, file->count);
        COMMAND_PUT_LINE("' ]]]");
    }
    (void)DecodeArg_DecodeEnd(command_state.arguments);
    return command_state.result;
}

/* The same, for program_runner. */
static result_t obey_request(const void *argument)
{
    const struct program_request *request = argument;

    return obey(&request->file);
}

/* Obeys a command file, as a program. If the program is ended by Program_Stop, as it is after
   "-help", that comes back to here. What was being obeyed before goes on as it was. FAULT: the
   original never sets *ended, though those who call this look at it. Here it is 0. Acorn: 11B3A */
result_t Command_ObeyFile(result_t *ended, const struct program_request *request)
{
    const struct command_state before = command_state;
    result_t result = program_runner->run_protected(obey_request, request);

    command_state = before;
    *ended = 0;
    return result;
}
