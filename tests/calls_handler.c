/* Makes the recorded calls of Handler. calls.h explains them. */
#include "calls.h"

/* Those that return errors, and those for Panos itself. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_handler(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Handler_DeclareConditionHandler:
        *result = (uint32_t)Handler_DeclareConditionHandler(a[0], a[1]);
        break;
    case P_Handler_CallHandler:
        *result = (uint32_t)Handler_CallHandler(a[0], a[1], AT(a[2]), AT(a[3]));
        break;
    case P_Handler_DeclareEventHandler:
        *result = (uint32_t)Handler_DeclareEventHandler(a[0], a[1], a[2], a[3]);
        break;
    case P_Handler_RemoveEventHandler:
        *result = (uint32_t)Handler_RemoveEventHandler(a[0], a[1], a[2]);
        break;
    case P_Handler_ControlEventVariable:
        *result = (uint32_t)Handler_ControlEventVariable(a[0], a[1], a[2], a[3]);
        break;
    case P_Handler_EventStatus:
        *result = (uint32_t)Handler_EventStatus(a[0]);
        break;
    case P_Handler_SetEventStatus:
        *result = (uint32_t)Handler_SetEventStatus(a[0], a[1]);
        break;
    case P_Handler_Initialise:
        Handler_Initialise(a[0]);
        break;
    case P_Handler_PushEnvironment:
        *result = (uint32_t)Handler_PushEnvironment();
        break;
    case P_Handler_PopEnvironment:
        Handler_PopEnvironment();
        break;
    case P_Handler_Signalled:
        Handler_Signalled((result_t)a[0], AT(a[1]));
        break;
    case P_Handler_Abandon:
        Handler_Abandon((result_t)a[0]);
        break;
    case P_Handler_EventHappened:
        *result = Handler_EventHappened(a[0]);
        break;
    case P_Handler_ServeEvents:
        Handler_ServeEvents(AT(a[0]));
        break;
    default:
        return false;
    }
    return true;
}

/* Those that signal errors. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
static bool call_handler_signal(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Handler_XDeclareEventHandler:
        Handler_XDeclareEventHandler(a[0], a[1], a[2], a[3]);
        break;
    case P_Handler_XRemoveEventHandler:
        Handler_XRemoveEventHandler(a[0], a[1], a[2]);
        break;
    case P_Handler_XControlEventVariable:
        *result = Handler_XControlEventVariable(a[0], a[1], a[2], a[3]);
        break;
    case P_Handler_XEventStatus:
        *result = Handler_XEventStatus(a[0]);
        break;
    case P_Handler_XSetEventStatus:
        *result = Handler_XSetEventStatus(a[0], a[1]);
        break;
    default:
        return false;
    }
    return true;
}

bool calls_handler(const struct call *call, uint32_t *result)
{
    return call_handler(call, result) || call_handler_signal(call, result);
}
