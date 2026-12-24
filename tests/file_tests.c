/* The recorded calls of File and Wild. */
#include "calls.h"
#include "file_vectors.h"

void file_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = file_calls,
        .count = sizeof file_calls / sizeof *file_calls,
        .io = true,
        .files = true,
    };

    calls_run(report, &set);
}
