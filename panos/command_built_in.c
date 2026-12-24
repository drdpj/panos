/* Command: the commands that are built in. From Panos 1.40, module 39 (11E0A to 12016, 12514 to
   12B38). The larger ones have files of their own. */
#include "command_private.h"
#include "decode_arg.h"
#include "io.h"
#include "machine.h"
#include "program_private.h"

enum {
    LINE_FEED = 10,
    RETURN = 13,
    FILE_COUNT = 124,
};

/* ---- Programs ---- */

/* Runs a program, whose arguments have no '-' in front if they are text for it. FAULT: the X
   procedures here signal an error. When the user is typing there is no program to signal it to, so
   the name of a file with more than 124 characters stops Panos. Acorn: 12749 */
static void start(bool is_command_file, const char *arguments, uint32_t count)
{
    const struct command_state before = command_state;
    char file[FILE_COUNT];
    char name[FILE_COUNT];
    char given[LINE_COUNT];
    address_t decoded;
    result_t ended = 0;

    command_state.interactive = true;
    if (Command_Decode(&decoded, "NAME/K, FILEname/A, ARGUMENTS/R['']", arguments, count)) {
        DecodeArg_XGetStringArg(file, sizeof file, "FILEname", 8, 1, decoded);
        DecodeArg_XGetStringArg(given, sizeof given, "ARGUMENTS", 9, 1, decoded);
        if (DecodeArg_XGetPresence("NAME", 4, decoded) != 0) {
            DecodeArg_XGetStringArg(name, sizeof name, "NAME", 4, 1, decoded);
        } else {
            String_CopyCC(file, sizeof file, name, sizeof name);
        }
        Command_Check((is_command_file ? Program_ObeyFile : Program_RunFile)(
            &ended, file, sizeof file, name, sizeof name, given, sizeof given));
        if (Command_Ok()) {
            Command_Check(ended);
        }
        Command_Check(DecodeArg_DecodeEnd(decoded));
    }
    command_state.finished = before.finished;
    command_state.interactive = before.interactive;
}

static void obey(const char *arguments, uint32_t count)
{
    start(true, arguments, count);
}

static void run(const char *arguments, uint32_t count)
{
    start(false, arguments, count);
}

/* ---- Waiting ---- */

/* Is this one of the streams that Panos remembers? They must stay open. */
static bool is_in_use(result_t stream)
{
    return stream == IO_InputStream() || stream == IO_ControlStream();
}

/* Waits for Return, from the keyboard or another stream. Acorn: 125BA */
static void wait(const char *arguments, uint32_t count)
{
    char name[FILE_COUNT];
    address_t decoded;

    if (!Command_Decode(&decoded, "CONTrol/K[KB:]", arguments, count)) {
        return;
    }
    if (Command_GetArgument(name, sizeof name, "control", decoded)) {
        result_t stream = IO_FindInput(name, sizeof name);

        Command_Check(stream);
        if (Command_Ok()) {
            result_t c = 0;

            while (c >= 0 && c != RETURN && c != LINE_FEED) {
                c = IO_SReadByte((stream_t)stream);
            }
            if (!is_in_use(stream)) {
                Command_Check(IO_CloseStream((stream_t)stream));
            }
            Command_Check(c);
        }
    }
    Command_Check(DecodeArg_DecodeEnd(decoded));
}

/* ---- For finding faults ---- */

static stream_t debug_stream; /* 0 if there is none */

void Command_ForgetDebug(void)
{
    debug_stream = 0;
    Debug_SetOutput(Machine_WriteChar);
}

/* Acorn: 1160C */
static void write_debug(uint8_t c)
{
    (void)IO_SWriteByte(debug_stream, c);
}

/* Sends the messages of Debug to a stream, or back to the screen. DIFFERENT: the original also
   closes the stream before the first, which is the address 0. Acorn: 12514 */
static void set_debug(const char *arguments, uint32_t count)
{
    result_t stream = 0;

    if (String_LengthC(arguments, count) != 0) {
        stream = IO_FindOutput(arguments, count);
        Command_Check(stream);
        if (stream < 0) {
            return;
        }
    }
    if (debug_stream != 0) {
        (void)IO_CloseStream(debug_stream);
    }
    debug_stream = (stream_t)stream;
    Debug_SetOutput(stream != 0 ? write_debug : Machine_WriteChar);
}

/* The original has a level for reports of the calls that programs make. There is nothing here that
   makes them, so this only checks its argument. Acorn: 12568 */
static void set_call_debug(const char *arguments, uint32_t count)
{
    static const char name[] = "Level";
    address_t decoded;
    uint32_t level;

    if (!Command_Decode(&decoded, "Level/C[1]", arguments, count)) {
        return;
    }
    Command_Check(DecodeArg_GetCardinalArg(&level, name, sizeof name - 1, 1, decoded));
    Command_Check(DecodeArg_DecodeEnd(decoded));
}

static void describe_store(const char *arguments, uint32_t count)
{
    (void)arguments;
    (void)count;
    Store_DescribeUsedChain();
}

/* ---- Others ---- */

/* Lists these commands, except those for finding faults. In a command file it does nothing, as the
   lines with ".help" there are for the file's own help. Acorn: 12676 */
static void show_help(const char *arguments, uint32_t count)
{
    static const char *const lines[] = {
        "Command Interpreter V1.28",
        "Commands built-in to the command interpreter are:",
        "",
        "  .quit                     : Exit command interpreter",
        "  .set  <Name> <Value>      : Set global variable",
        "  .delete <Name>            : Delete global variable",
        "  .swd  <Path>              : Set working directory",
        "  .pwd                      : Print working directory",
        "  .obey <File> <ArgList>    : Execute command file",
        "  .run  <File> <ArgList>    : Run a relocatable image",
        "  .path <SearchPath>        : Specify program search path",
        "  .cache <File(s)> [<Name>] : Load/concatenate file(s) to file in store:",
        "  .singleFloppy             : Map drives 1/3/5 to 0/2/4 (for ACW)",
        "  .dualFloppy               : Cancels effect of .singleFloppy",
        "  .compatible               : Make Panos 1.4 compatible with 1.10",
        "  .wait                     : Wait for <return>",
        "  .echo <Message>           : Print message",
        "  .help                     : Print this text",
    };

    (void)arguments;
    (void)count;
    for (uint32_t i = 0; command_state.interactive && i < sizeof lines / sizeof *lines; i++) {
        Command_PutLine(lines[i], String_LengthS(lines[i]));
    }
}

/* For discs with names that aren't Panos's. There is no command that puts this back. Acorn: 12B02
 */
static void use_other_names(const char *arguments, uint32_t count)
{
    (void)arguments;
    (void)count;
    file_has_other_names = true;
}

/* For commands about the drives of a BBC Micro, and about DFS discs, which aren't here. The
   original sets variables of its modules 21 and 24. Acorn: 08B1B, 12AE5 */
static void do_nothing(const char *arguments, uint32_t count)
{
    (void)arguments;
    (void)count;
}

/* Acorn: 12B1C */
static void quit(const char *arguments, uint32_t count)
{
    (void)arguments;
    (void)count;
    command_state.finished = true;
}

struct built_in {
    const char *name;
    void (*procedure)(const char *arguments, uint32_t count);
};

/* Obeys a command that begins with a '.'. A '.' alone is for a remark. Acorn: 1286A */
void Command_BuiltIn(const char *name, uint32_t name_count, const char *arguments, uint32_t count)
{
    static const struct built_in commands[] = {
        {".Set", Command_Set},
        {".Swd", Command_SetDirectory},
        {".Pwd", Command_ShowDirectory},
        {".Obey", obey},
        {".Run", run},
        {".Echo", Command_Echo},
        {".Delete", Command_Delete},
        {".Path", Command_SetPath},
        {".Newcommand", Command_UsePath},
        {".Wait", wait},
        {".Help", show_help},
        {".StoreChains", describe_store},
        {".Debug", set_debug},
        {".ProcDebug", set_call_debug},
        {".Cache", Command_Cache},
        {".SingleFloppy", do_nothing},
        {".DualFloppy", do_nothing},
        {".Compatible", do_nothing},
        {".NonPanosFS", use_other_names},
        {".Quit", quit},
    };

    if (name[1] == 0) {
        return;
    }
    for (uint32_t i = 0; i < sizeof commands / sizeof *commands; i++) {
        const char *found = commands[i].name;

        if (String_EqualNoCaseCC(found, String_LengthS(found), name, name_count)) {
            commands[i].procedure(arguments, count);
            return;
        }
    }
    Command_Check(Command_Error(COMMAND_NOT_BUILT_IN, name, name_count));
}
