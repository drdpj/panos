/* Memory for the compiler, and what went wrong. */
#include "native.h"

enum {
    MEMORY_SIZE = 4 * 1024 * 1024,
    ALIGNMENT = 8,
};

static uint8_t memory[MEMORY_SIZE] __attribute__((aligned(ALIGNMENT)));
static uint32_t used;
static const char *failure;

void native_start_memory(void)
{
    used = 0;
    failure = 0;
}

void *native_allocate(uint32_t size)
{
    size = (size + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT;
    if (size > sizeof memory - used) {
        native_fail("the program is too large");
        used = 0;
    }
    uint8_t *const result = memory + used;
    used += size;
    for (uint32_t i = 0; i < size; i++) {
        result[i] = 0;
    }
    return result;
}

uint32_t native_memory_used(void)
{
    return used;
}

void native_forget(uint32_t old_use)
{
    used = old_use;
}

bool native_is_kept(const void *thing)
{
    return !thing || (uint32_t)((const uint8_t *)thing - memory) < used;
}

void native_fail(const char *message)
{
    if (!failure) {
        failure = message;
    }
}

const char *native_failure(void)
{
    return failure;
}
