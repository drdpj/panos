/* The recorded calls of DecodeArg. */
#include "calls.h"
#include "decode_vectors.h"

void decode_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = decode_calls,
        .count = sizeof decode_calls / sizeof *decode_calls,
        .io = true,
        .files = true,
    };

    calls_run(report, &set);
}
