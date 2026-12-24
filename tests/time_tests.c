/* The recorded calls of TimeAndDate. */
#include "calls.h"
#include "time_vectors.h"

void time_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = time_calls,
        .count = sizeof time_calls / sizeof *time_calls,
    };

    calls_run(report, &set);
}
