/* These stand in for procedures of Panos that aren't converted yet. Outside a test, a range error
   stops Panos.

   Procedures of File, Handler, Command and Loader are here too, so that a test can replace them.
   compile.py compiles the real ones with other names: Real_CheckName and so on. */
#include "../panos/file.h"
#include "../panos/program_private.h"
#include "error_file.h"
#include "script.h"

void System_RangeError(uint32_t kind)
{
    static const char message[] = "range error";

    (void)kind;
    if (script && script->range_error) {
        script->range_error();
        return;
    }
    Debug_Panic(message, sizeof message);
}

/* ---- Loader ---- */

void Real_ForEachModule(void (*procedure)(uint32_t module, void *argument), void *argument);
result_t Real_RunFile(result_t *ended, const struct program_request *request);
result_t Real_PushLoader(void);
void Real_PopLoader(void);

void Loader_ForEachModule(void (*procedure)(uint32_t module, void *argument), void *argument)
{
    if (script && script->for_each_module) {
        script->for_each_module(procedure, argument);
        return;
    }
    Real_ForEachModule(procedure, argument);
}

result_t Loader_RunFile(result_t *ended, const struct program_request *request)
{
    if (script && script->run_image) {
        return script->run_image(ended, request);
    }
    return Real_RunFile(ended, request);
}

result_t Loader_PushEnvironment(void)
{
    return script && script->push_loader ? script->push_loader() : Real_PushLoader();
}

void Loader_PopEnvironment(void)
{
    if (script && script->pop_loader) {
        script->pop_loader();
        return;
    }
    Real_PopLoader();
}

/* ---- Handler ---- */

void Real_SystemSignal(result_t error, uint32_t arguments);

void Handler_SystemSignal(result_t error, uint32_t arguments)
{
    if (script && script->signal) {
        script->signal(error, arguments);
        return;
    }
    Real_SystemSignal(error, arguments);
}

/* ---- Command ---- */

result_t Real_ObeyFile(result_t *ended, const struct program_request *request);

result_t Command_ObeyFile(result_t *ended, const struct program_request *request)
{
    if (script && script->obey_file) {
        return script->obey_file(ended, request);
    }
    return Real_ObeyFile(ended, request);
}

/* ---- File ---- */

result_t Real_CheckName(char *name, uint32_t count, bool logical);
result_t Real_GetFileInformation(struct file_information *information, struct time_stamp *date,
                                 const char *name, uint32_t count);
result_t Real_LoadFile(const char *name, uint32_t count, uint32_t length, address_t address);

result_t File_CheckName(char *name, uint32_t count, bool logical)
{
    if (script && script->check_name) {
        return script->check_name(name, count, logical);
    }
    return Real_CheckName(name, count, logical);
}

/* The error texts are wanted before there are any discs, so "!PError" is in the program. */
static bool is_error_file(const char *name, uint32_t count)
{
    return String_EqualNoCaseCC(name, count, "!PError", 7);
}

result_t File_GetFileInformation(struct file_information *information, struct time_stamp *date,
                                 const char *name, uint32_t count)
{
    if (script && script->file_information) {
        return script->file_information(information, name, count);
    }
    if (!script && is_error_file(name, count)) {
        information->length = sizeof error_file - 1;
        return FILE_IS_FILE;
    }
    return Real_GetFileInformation(information, date, name, count);
}

result_t File_LoadFile(const char *name, uint32_t count, uint32_t length, address_t address)
{
    char *to = AT(address);

    if (script && script->load_file) {
        return script->load_file(name, count, length, address);
    }
    if (script || !is_error_file(name, count)) {
        return Real_LoadFile(name, count, length, address);
    }
    for (uint32_t i = 0; i < length; i++) {
        to[i] = error_file[i];
    }
    return 0;
}
