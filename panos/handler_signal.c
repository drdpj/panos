/* Handler: the same procedures, but an error is signalled and not returned. From Panos 1.40, module
   32. */
#include "handler.h"

/* Acorn: 0D147 */
void Handler_XDeclareConditionHandler(address_t handler, uint32_t module)
{
    result_t result = Handler_DeclareConditionHandler(handler, module);

    if (result < 0) {
        Handler_SystemSignal(result, 1);
    }
}

/* Acorn: 0D68C */
void Handler_XDeclareEventHandler(address_t handler, uint32_t event, uint32_t action,
                                  uint32_t handle)
{
    result_t result = Handler_DeclareEventHandler(handler, event, action, handle);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
}

/* Acorn: 0D764 */
void Handler_XRemoveEventHandler(address_t handler, uint32_t event, uint32_t handle)
{
    result_t result = Handler_RemoveEventHandler(handler, event, handle);

    if (result < 0) {
        Handler_SystemSignal(result, 3);
    }
}

/* Acorn: 0D5EA */
uint32_t Handler_XControlEventVariable(uint32_t event, uint32_t action, address_t variable,
                                       uint32_t value)
{
    result_t result = Handler_ControlEventVariable(event, action, variable, value);

    if (result < 0) {
        Handler_SystemSignal(result, 4);
    }
    return (uint32_t)result;
}

/* Acorn: 0D7CF */
uint32_t Handler_XEventStatus(uint32_t event)
{
    result_t result = Handler_EventStatus(event);

    if (result < 0) {
        Handler_SystemSignal(result, 1);
    }
    return (uint32_t)result;
}

/* Acorn: 0D8A6 */
uint32_t Handler_XSetEventStatus(uint32_t event, uint32_t status)
{
    result_t result = Handler_SetEventStatus(event, status);

    if (result < 0) {
        Handler_SystemSignal(result, 2);
    }
    return (uint32_t)result;
}
