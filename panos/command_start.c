/* Command: what happens before the user types the first line. From Panos 1.40, module 39 (12FC6 to
   1319F). */
#include "command_private.h"
#include "io.h"

/* Acorn: 13183 */
void Command_Initialise(void)
{
    static const struct command_state start = {.arguments = NIL};

    command_state = start;
    Command_ForgetDebug();
}

/* If something fails here, Panos can't start. Acorn: 1303C, 13068 */
static void must_work(result_t result, const char *what)
{
    static const char module[] = "Command";

    if (result < 0) {
        Debug_InitialisationFails(module, sizeof module - 1, what, String_LengthS(what));
    }
}

static void open_stream(result_t stream, result_t (*use)(stream_t stream))
{
    must_work(stream >= 0 ? use((stream_t)stream) : stream, "I/O setup failure");
}

static void set_string(const char *name, const char *value)
{
    result_t result =
        GlobalString_SetGlobalString(name, String_LengthS(name), value, String_LengthS(value));

    Command_Check(result);
    must_work(result, "- ");
}

/* Obeys a command file if there is one with this name. Acorn: 12FC6 */
static bool obey_if_there(const char *name)
{
    struct file_information information;
    struct time_stamp date;
    char line[48];
    const uint32_t count = String_LengthS(name);

    if (File_GetFileInformation(&information, &date, name, count) != FILE_IS_FILE) {
        return false;
    }
    String_ConcatCC(".Obey ", 6, name, count, line, sizeof line);
    String_ConcatCC(line, sizeof line, " -NoVerbose", 11, line, sizeof line);
    (void)Command_InterpretString(line, sizeof line);
    return true;
}

/* A name that ends with '-' has no extension, so nothing is added to it. Acorn: 1308A */
void Command_Begin(void)
{
    static const char quiet[] = ".Debug null:";

    open_stream(IO_FindUpdate("tt:", 3), IO_SelectInput);
    open_stream(IO_FindOutput("vdu:", 4), IO_SelectOutput);
    open_stream(IO_FindOutput("vdu:", 4), IO_SetErrorStream);
    open_stream(IO_FindUpdate("tt:", 3), IO_SetControlStream);
    command_state.result = 0;
    set_string("CLI$Prompt", "-> ");
    set_string("CLI$Stop", "-64");
    set_string("CLI$ResultCode", "16_4");
    command_state.interactive = true;
    if (!obey_if_there("!Debug-")) {
        (void)Command_InterpretString(quiet, sizeof quiet - 1);
        if (!obey_if_there("!Panos-")) {
            (void)obey_if_there("$.!Panos-");
        }
    }
}

result_t Command_Main(void)
{
    Command_Begin();
    return Command_InterpretCommands();
}
