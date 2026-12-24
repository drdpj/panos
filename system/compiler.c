/* Procedures that the compiler may call, and that a C library would have. */

#include <stdint.h>

/* NOLINTBEGIN(misc-use-internal-linkage) */
void *memset(void *to, int value, __SIZE_TYPE__ count);
void *memcpy(void *to, const void *from, __SIZE_TYPE__ count);
/* NOLINTEND(misc-use-internal-linkage) */

void *memset(void *to, int value, __SIZE_TYPE__ count)
{
    uint8_t *bytes = to;

    for (__SIZE_TYPE__ i = 0; i < count; i++) {
        bytes[i] = (uint8_t)value;
    }
    return to;
}

void *memcpy(void *to, const void *from, __SIZE_TYPE__ count)
{
    uint8_t *to_bytes = to;
    const uint8_t *from_bytes = from;

    for (__SIZE_TYPE__ i = 0; i < count; i++) {
        to_bytes[i] = from_bytes[i];
    }
    return to;
}
