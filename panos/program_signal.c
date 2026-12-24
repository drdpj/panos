/* Program: the same procedures, but an error is signalled and not returned. From Panos 1.40, module
   37. If the caller deals with the error and goes on, it gets 0. */
#include "program_private.h"

/* Returns what the program ended with. Acorn: 10D19 */
result_t Program_XRunFile(const char *file, uint32_t file_count, const char *name,
                          uint32_t name_count, const char *arguments, uint32_t arguments_count)
{
    result_t ended = 0;
    result_t error =
        Program_RunFile(&ended, file, file_count, name, name_count, arguments, arguments_count);

    if (error < 0) {
        Handler_SystemSignal(error, 6);
    }
    return ended;
}

/* Returns what the program ended with. Acorn: 10D80 */
result_t Program_XObeyFile(const char *file, uint32_t file_count, const char *name,
                           uint32_t name_count, const char *arguments, uint32_t arguments_count)
{
    result_t ended = 0;
    result_t error =
        Program_ObeyFile(&ended, file, file_count, name, name_count, arguments, arguments_count);

    if (error < 0) {
        Handler_SystemSignal(error, 6);
    }
    return ended;
}

/* Returns what the program ended with. Acorn: 10DB8 */
result_t Program_XCallProcedure(const char *file, uint32_t file_count, const char *procedure,
                                uint32_t procedure_count, const char *name, uint32_t name_count,
                                const char *arguments, uint32_t arguments_count)
{
    result_t ended = 0;
    result_t error = Program_CallProcedure(&ended, file, file_count, procedure, procedure_count,
                                           name, name_count, arguments, arguments_count);

    if (error < 0) {
        Handler_SystemSignal(error, 8);
    }
    return ended;
}

/* Returns what the program ended with. Acorn: 111AB */
result_t Program_XExecute(const char *file, uint32_t file_count, const char *name,
                          uint32_t name_count, const char *arguments, uint32_t arguments_count)
{
    result_t ended = 0;
    result_t error =
        Program_Execute(&ended, file, file_count, name, name_count, arguments, arguments_count);

    if (error < 0) {
        Handler_SystemSignal(error, 6);
    }
    return ended;
}

/* Acorn: 10E1C */
result_t Program_XCall(const char *file, uint32_t file_count, const char *procedure,
                       uint32_t procedure_count, const char *arguments, uint32_t arguments_count)
{
    result_t result =
        Program_Call(file, file_count, procedure, procedure_count, arguments, arguments_count);

    if (result < 0) {
        Handler_SystemSignal(result, 6);
    }
    return result;
}

/* Returns what the program ended with. A program that ends with an error signals it
   again here.
   FAULT: the original never returns after a program that ended well. Its last instruction stops the
   caller, as the Modula-2 had no RETURN. Acorn: 10E6E */
result_t Program_XRun(const char *file, uint32_t file_count, const char *arguments,
                      uint32_t arguments_count)
{
    result_t result = Program_Run(file, file_count, arguments, arguments_count);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
    System_RangeError(0);
    return result;
}

/* Acorn: 10EBB */
result_t Program_XObey(const char *file, uint32_t file_count, const char *arguments,
                       uint32_t arguments_count)
{
    result_t result = Program_Obey(file, file_count, arguments, arguments_count);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
    return result;
}

/* Acorn: 11201 */
result_t Program_XCallRunOrObey(const char *name, uint32_t name_count, const char *file,
                                uint32_t file_count, const char *arguments,
                                uint32_t arguments_count)
{
    result_t result =
        Program_CallRunOrObey(name, name_count, file, file_count, arguments, arguments_count);

    if (result < 0) {
        Handler_SystemSignal(result, 6);
    }
    return result;
}

/* Acorn: 11245 */
result_t Program_XInvoke(const char *name, uint32_t name_count, const char *arguments,
                         uint32_t arguments_count)
{
    result_t result = Program_Invoke(name, name_count, arguments, arguments_count);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
    return result;
}

/* Acorn: 11366 */
void Program_XSetKnownCommandsPath(const char *path, uint32_t count)
{
    result_t result = Program_SetKnownCommandsPath(path, count);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
}
