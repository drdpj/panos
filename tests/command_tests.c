/* The recorded calls of Command. */
#include "calls.h"
#include "command_vectors.h"

void command_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = command_calls,
        .count = sizeof command_calls / sizeof *command_calls,
        .io = true,
        .files = true,
        .commands = true,
    };

    calls_run(report, &set);
}
