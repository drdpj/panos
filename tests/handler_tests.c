/* The recorded calls of Handler. */
#include "calls.h"
#include "handler_vectors.h"

void handler_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = handler_calls,
        .count = sizeof handler_calls / sizeof *handler_calls,
        .io = true,
    };

    calls_run(report, &set);
}
