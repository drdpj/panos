/* The recorded calls of Program and Random. */
#include "calls.h"
#include "program_vectors.h"

void program_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = program_calls,
        .count = sizeof program_calls / sizeof *program_calls,
        .io = true,
        .files = true,
    };

    calls_run(report, &set);
}
