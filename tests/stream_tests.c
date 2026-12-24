/* The recorded calls of streams on files. */
#include "calls.h"
#include "stream_vectors.h"

void stream_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = stream_calls,
        .count = sizeof stream_calls / sizeof *stream_calls,
        .io = true,
        .files = true,
    };

    calls_run(report, &set);
}
