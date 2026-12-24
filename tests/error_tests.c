/* The recorded calls of Error and GlobalString. */
#include "calls.h"
#include "error_vectors.h"

void error_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = error_calls,
        .count = sizeof error_calls / sizeof *error_calls,
    };

    calls_run(report, &set);
}
