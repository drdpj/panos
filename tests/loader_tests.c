/* The recorded calls that use Loader. */
#include "calls.h"
#include "loader_vectors.h"

void loader_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = loader_calls,
        .count = sizeof loader_calls / sizeof *loader_calls,
        .io = true,
        .files = true,
        .loader = true,
    };

    calls_run_with_store(report, &set);
}
