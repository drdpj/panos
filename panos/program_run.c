/* Program: running a program. From Panos 1.40, module 37 (10B08 to 10EDD). */
#include "handler.h"
#include "io.h"
#include "program_private.h"
#include "random.h"

/* An error of Program's own. Acorn: 10B08, 10B1E */
result_t Program_Error(uint32_t code, const char *text, uint32_t count)
{
    return Error_WithText(FACILITY_CONTROL, code, text, count);
}

/* Makes an error say that it was a procedure of Program that the caller used. A result that isn't
   an error stays as it is. Acorn: 10B34 */
result_t Program_ThroughProgram(result_t error)
{
    const uint32_t interface = 0xFFu << 20;

    if (error >= 0) {
        return error;
    }
    return (result_t)(((uint32_t)error & ~interface) | (uint32_t)FACILITY_CONTROL << 20);
}

/* ---- Environments ---- */

/* What a program must have of its own, so that nothing it does is left when it ends. */
struct environment_part {
    result_t (*push)(void);
    void (*pop)(void);
};

enum {
    RECORD_SIZE = 28,
};

/* The original keeps the addresses of the program's three texts in a record in the heap. Here they
   are in a structure on the stack. The store is still taken, so that a program finds the heap just
   as it was. It goes with the rest of the program's store. Acorn: 10B56, 10BB2 */
static result_t take_record(void)
{
    address_t record;

    return Store_SystemAllocateHere(&record, RECORD_SIZE);
}

static void leave_record(void)
{
}

static const struct environment_part parts[] = {
    {Store_PushEnvironment, Store_PopEnvironment},   /* its store */
    {Random_PushEnvironment, Random_PopEnvironment}, /* its random numbers */
    {IO_PushEnvironment, IO_PopEnvironment},         /* its streams */
    {take_record, leave_record},
    {Handler_PushEnvironment, Handler_PopEnvironment}, /* its events and handlers */
    {Loader_PushEnvironment, Loader_PopEnvironment},   /* its modules */
};

enum {
    PART_COUNT = sizeof parts / sizeof *parts,
};

/* Runs a program in an environment of its own. If an event has ended it, the result is the error
   for that. Acorn: 10BF1 */
result_t Program_Perform(program_action_t action, result_t *ended,
                         const struct program_request *request)
{
    const struct program program = {
        .name = request->name.text,
        .name_length = String_LengthC(request->name.text, request->name.count),
        .file_name = request->file.text,
        .file_name_length = String_LengthC(request->file.text, request->file.count),
        .arguments = request->arguments.text,
        .arguments_length = String_LengthC(request->arguments.text, request->arguments.count),
    };
    const struct program *caller = program_running;
    result_t result = 0;
    uint32_t pushed = 0;

    while (pushed < PART_COUNT && result >= 0) {
        result = parts[pushed].push();
        pushed += result >= 0 ? 1 : 0;
    }
    if (result >= 0) {
        program_running = &program;
        result = action(ended, request);
        program_running = caller;
    }
    for (; pushed > 0; pushed--) {
        parts[pushed - 1].pop();
    }
    if (result >= 0 && handler_event_waiting != 0) {
        result = handler_event_error;
    }
    return result;
}

/* ---- Files ---- */

static result_t run(program_action_t action, result_t *ended, const struct program_request *request)
{
    result_t result = Program_Perform(action, ended, request);

    if (result < 0) {
        *ended = 0;
    }
    return Program_ThroughProgram(result);
}

/* Runs a relocatable image. Acorn: 10CDF */
result_t Program_RunFile(result_t *ended, const char *file, uint32_t file_count, const char *name,
                         uint32_t name_count, const char *arguments, uint32_t arguments_count)
{
    const struct program_request request = {
        .file = {file, file_count},
        .name = {name, name_count},
        .arguments = {arguments, arguments_count},
    };

    return run(Loader_RunFile, ended, &request);
}

/* Obeys a command file. Acorn: 10D46 */
result_t Program_ObeyFile(result_t *ended, const char *file, uint32_t file_count, const char *name,
                          uint32_t name_count, const char *arguments, uint32_t arguments_count)
{
    const struct program_request request = {
        .file = {file, file_count},
        .name = {name, name_count},
        .arguments = {arguments, arguments_count},
    };

    return run(Command_ObeyFile, ended, &request);
}

/* The same, but the program has the name of its file, and what it ended with is returned.
   Acorn: 10E45 */
result_t Program_Run(const char *file, uint32_t file_count, const char *arguments,
                     uint32_t arguments_count)
{
    result_t ended = 0;
    result_t result =
        Program_RunFile(&ended, file, file_count, file, file_count, arguments, arguments_count);

    return result < 0 ? result : ended;
}

/* Acorn: 10E92 */
result_t Program_Obey(const char *file, uint32_t file_count, const char *arguments,
                      uint32_t arguments_count)
{
    result_t ended = 0;
    result_t result =
        Program_ObeyFile(&ended, file, file_count, file, file_count, arguments, arguments_count);

    return result < 0 ? result : ended;
}

/* ---- Procedures ---- */

/* Acorn: 10DAD */
/* NOLINTNEXTLINE(readability-non-const-parameter): it would be set if this were written */
result_t Program_CallProcedure(result_t *ended, const char *file, uint32_t file_count,
                               const char *procedure, uint32_t procedure_count, const char *name,
                               uint32_t name_count, const char *arguments, uint32_t arguments_count)
{
    (void)ended;
    (void)file;
    (void)file_count;
    (void)procedure;
    (void)procedure_count;
    (void)name;
    (void)name_count;
    (void)arguments;
    (void)arguments_count;
    return Program_Error(PROGRAM_NO_CALLS, "", 1);
}

/* Acorn: 10DED */
result_t Program_Call(const char *file, uint32_t file_count, const char *procedure,
                      uint32_t procedure_count, const char *arguments, uint32_t arguments_count)
{
    result_t ended = 0;
    result_t result = Program_CallProcedure(&ended, file, file_count, procedure, procedure_count,
                                            procedure, procedure_count, arguments, arguments_count);

    return result < 0 ? result : ended;
}
