/* The recorded calls of String, Store and Debug. */
#include "calls.h"
#include "calls_vectors.h"

void calls_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = calls,
        .count = sizeof calls / sizeof *calls,
    };

    calls_run(report, &set);
}
