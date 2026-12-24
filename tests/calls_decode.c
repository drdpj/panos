/* Makes the recorded calls of DecodeArg, and of a part of Program. calls.h explains them. */
#include "calls.h"

static struct program program;

/* Says which program is running. Returns false if the recording isn't about this. */
bool calls_set_decode(const struct call *call)
{
    const uint32_t *a = call->arguments;

    if (call->procedure != P_PROGRAM) {
        return false;
    }
    program.name = AT(a[0]);
    program.name_length = a[1];
    program.file_name = AT(a[0]);
    program.file_name_length = a[1];
    program.arguments = AT(a[2]);
    program.arguments_length = a[3];
    program_running = &program;
    return true;
}

/* Those that return errors. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_decode(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_DecodeArg_DecodeInit:
        *result = (uint32_t)DecodeArg_DecodeInit(AT(a[0]), AT(a[1]), a[2], AT(a[3]), a[4]);
        break;
    case P_DecodeArg_ArgumentInit:
        *result = (uint32_t)DecodeArg_ArgumentInit(AT(a[0]), AT(a[1]), a[2], a[3] != 0, a[4] != 0,
                                                   AT(a[5]), a[6], a[7]);
        break;
    case P_DecodeArg_GetFileArg:
        *result = (uint32_t)DecodeArg_GetFileArg(AT(a[0]), a[1], AT(a[2]), AT(a[3]), AT(a[4]), a[5],
                                                 a[6], a[7]);
        break;
    case P_DecodeArg_GetStringArg:
        *result =
            (uint32_t)DecodeArg_GetStringArg(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4], a[5], a[6]);
        break;
    case P_DecodeArg_GetStateArg:
        *result = (uint32_t)DecodeArg_GetStateArg(AT(a[0]), AT(a[1]), a[2], a[3]);
        break;
    case P_DecodeArg_GetPresence:
        *result = (uint32_t)DecodeArg_GetPresence(AT(a[0]), AT(a[1]), a[2], a[3]);
        break;
    case P_DecodeArg_GetIntegerArg:
        *result = (uint32_t)DecodeArg_GetIntegerArg(AT(a[0]), AT(a[1]), a[2], a[3], a[4]);
        break;
    case P_DecodeArg_GetCardinalArg:
        *result = (uint32_t)DecodeArg_GetCardinalArg(AT(a[0]), AT(a[1]), a[2], a[3], a[4]);
        break;
    case P_DecodeArg_GetBooleanArg:
        *result = (uint32_t)DecodeArg_GetBooleanArg(AT(a[0]), AT(a[1]), a[2], a[3], a[4]);
        break;
    case P_DecodeArg_GetNumberOfValues:
        *result = (uint32_t)DecodeArg_GetNumberOfValues(AT(a[0]), AT(a[1]), a[2], a[3]);
        break;
    case P_DecodeArg_Substitute:
        *result = (uint32_t)DecodeArg_Substitute(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4], a[5]);
        break;
    case P_DecodeArg_DecodeEnd:
        *result = (uint32_t)DecodeArg_DecodeEnd(a[0]);
        break;
    default:
        return false;
    }
    return true;
}

/* Those that signal errors. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_decode_signal(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_DecodeArg_XDecodeInit:
        *result = DecodeArg_XDecodeInit(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_DecodeArg_XArgumentInit:
        *result =
            DecodeArg_XArgumentInit(AT(a[0]), a[1], a[2] != 0, a[3] != 0, AT(a[4]), a[5], a[6]);
        break;
    case P_DecodeArg_XGetStateArg:
        *result = DecodeArg_XGetStateArg(AT(a[0]), a[1], a[2]);
        break;
    case P_DecodeArg_XGetPresence:
        *result = DecodeArg_XGetPresence(AT(a[0]), a[1], a[2]);
        break;
    case P_DecodeArg_XGetStringArg:
        *result = DecodeArg_XGetStringArg(AT(a[0]), a[1], AT(a[2]), a[3], a[4], a[5]);
        break;
    case P_DecodeArg_XGetFileArg:
        *result = DecodeArg_XGetFileArg(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4], a[5], a[6]);
        break;
    case P_DecodeArg_XGetBooleanArg:
        *result = DecodeArg_XGetBooleanArg(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_DecodeArg_XGetIntegerArg:
        *result = (uint32_t)DecodeArg_XGetIntegerArg(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_DecodeArg_XGetCardinalArg:
        *result = DecodeArg_XGetCardinalArg(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_DecodeArg_XGetNumberOfValues:
        *result = DecodeArg_XGetNumberOfValues(AT(a[0]), a[1], a[2]);
        break;
    case P_DecodeArg_XSubstitute:
        *result = DecodeArg_XSubstitute(AT(a[0]), a[1], AT(a[2]), a[3], a[4]);
        break;
    case P_DecodeArg_XDecodeEnd:
        DecodeArg_XDecodeEnd(a[0]);
        break;
    default:
        return false;
    }
    return true;
}

/* Those of Program. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_program(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Program_SwitchRequired:
        *result = Program_SwitchRequired(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_Program_VerbosityRequired:
        *result = Program_VerbosityRequired(a[0]);
        break;
    case P_Program_Verbosity:
        *result = Program_Verbosity();
        break;
    case P_Program_HelpRequired:
        *result = Program_HelpRequired(a[0], (result_t)a[1]);
        break;
    case P_Program_IdentifyRequired:
        *result = Program_IdentifyRequired(a[0], (result_t)a[1]);
        break;
    case P_Program_Arguments:
        *result = Program_Arguments(AT(a[0]), a[1]);
        break;
    case P_Program_FileName:
        *result = Program_FileName(AT(a[0]), a[1]);
        break;
    case P_Program_Stop:
        Program_Stop((result_t)a[0]);
        break;
    default:
        return false;
    }
    return true;
}

bool calls_decode(const struct call *call, uint32_t *result)
{
    return call_decode(call, result) || call_decode_signal(call, result) ||
           call_program(call, result);
}
