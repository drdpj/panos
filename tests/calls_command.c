/* Makes the recorded calls of Command. calls.h explains them. */
#include "../panos/command_private.h"
#include "calls.h"

/* Says who is giving the commands. Returns false if the recording isn't about this. */
bool calls_set_command(const struct call *call)
{
    if (call->procedure != P_INTERACTIVE) {
        return false;
    }
    command_state.interactive = call->arguments[0] != 0;
    return true;
}

bool calls_command(const struct call *call, uint32_t *result)
{
    const char *line = AT(call->arguments[0]);
    const uint32_t count = call->arguments[1];

    switch (call->procedure) {
    case P_Command_Initialise:
        Command_Initialise();
        break;
    case P_Command_Main:
        *result = (uint32_t)Command_Main();
        break;
    case P_Command_InterpretString:
        *result = (uint32_t)Command_InterpretString(line, count);
        break;
    case P_Command_InterpretCommands:
        *result = (uint32_t)Command_InterpretCommands();
        break;
    case P_Command_XInterpretString:
        *result = (uint32_t)Command_XInterpretString(line, count);
        break;
    case P_Command_XInterpretCommands:
        *result = (uint32_t)Command_XInterpretCommands();
        break;
    default:
        return false;
    }
    return true;
}
