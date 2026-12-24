/* Makes the recorded calls of Error and GlobalString. calls.h explains them. */
#include "calls.h"

/* Those that make errors and keep their information. */
static bool call_errors(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Error_Initialise:
        Error_Initialise();
        break;
    case P_Error_LoadTexts:
        Error_LoadTexts();
        break;
    case P_Error_WithText:
        *result = (uint32_t)Error_WithText(a[0], a[1], AT(a[2]), a[3]);
        break;
    case P_Error_FromBBC:
        *result = (uint32_t)Error_FromBBC(a[0]);
        break;
    case P_Error_FromBBCWithText:
        *result = (uint32_t)Error_FromBBCWithText(a[0], AT(a[1]), a[2]);
        break;
    case P_Error_BufferError:
        *result = (uint32_t)PANOS_BUFFER_ERROR(a[0]);
        break;
    case P_Error_SetErrorInformation:
        *result = (uint32_t)Error_SetErrorInformation((result_t)a[0], AT(a[1]), a[2]);
        break;
    case P_Error_ClearErrorInformationCache:
        Error_ClearErrorInformationCache();
        break;
    default:
        return false;
    }
    return true;
}

/* Those that find out about errors. */
static bool call_messages(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Error_GetErrorInformation:
        *result = (uint32_t)Error_GetErrorInformation(AT(a[0]), a[1], AT(a[2]), (result_t)a[3]);
        break;
    case P_Error_XGetErrorInformation:
        *result = Error_XGetErrorInformation(AT(a[0]), a[1], (result_t)a[2]);
        break;
    case P_Error_GetErrorMessage:
        *result =
            (uint32_t)Error_GetErrorMessage(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4], AT(a[5]),
                                            AT(a[6]), a[7], AT(a[8]), (result_t)a[9]);
        break;
    case P_Error_XGetErrorMessage:
        *result = Error_XGetErrorMessage(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), AT(a[5]), a[6],
                                         AT(a[7]), (result_t)a[8]);
        break;
    default:
        return false;
    }
    return true;
}

static bool call_global_strings(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_GlobalString_Initialise:
        GlobalString_Initialise(a[0]);
        break;
    case P_GlobalString_GetGlobalString:
        *result = (uint32_t)GlobalString_GetGlobalString(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4]);
        break;
    case P_GlobalString_SetGlobalString:
        *result = (uint32_t)GlobalString_SetGlobalString(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_GlobalString_DeleteGlobalString:
        *result = (uint32_t)GlobalString_DeleteGlobalString(AT(a[0]), a[1]);
        break;
    case P_GlobalString_GetGlobalStringName:
        *result = (uint32_t)GlobalString_GetGlobalStringName(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_GlobalString_XGetGlobalString:
        *result = GlobalString_XGetGlobalString(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_GlobalString_XSetGlobalString:
        GlobalString_XSetGlobalString(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_GlobalString_XDeleteGlobalString:
        GlobalString_XDeleteGlobalString(AT(a[0]), a[1]);
        break;
    case P_GlobalString_XGetGlobalStringName:
        GlobalString_XGetGlobalStringName(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    default:
        return false;
    }
    return true;
}

bool calls_error(const struct call *call, uint32_t *result)
{
    return call_errors(call, result) || call_messages(call, result) ||
           call_global_strings(call, result);
}
