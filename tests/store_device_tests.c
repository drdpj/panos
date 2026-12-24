/* The recorded calls that use the device "store:". */
#include "../panos/store_device_private.h"
#include "calls.h"
#include "store_device_vectors.h"

enum {
    TEST_EXTENT_SIZE = 400, /* store_device_original.py has it too */
};

/* Runs recorded calls that can use the device. */
void calls_run_with_store(struct report *report, const struct call_set *set)
{
    const int32_t old_size = store_device_extent_size;

    store_device_extent_size = TEST_EXTENT_SIZE;
    calls_run(report, set);
    store_device_extent_size = old_size;
    store_device.sections = NIL;
}

void store_device_tests(struct report *report)
{
    static const struct call_set set = {
        .calls = store_device_calls,
        .count = sizeof store_device_calls / sizeof *store_device_calls,
        .io = true,
        .files = true,
    };

    calls_run_with_store(report, &set);
}
