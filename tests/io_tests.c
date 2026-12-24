/* The recorded calls of IO. */
#include "calls.h"
#include "io_vectors.h"

void io_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = io_calls,
        .count = sizeof io_calls / sizeof *io_calls,
        .io = true,
    };

    calls_run(report, &set);
}
