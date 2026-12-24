/* x86: what a native program needs when it is loaded. */
#include "run.h"

/* pushes the address of the arguments, calls the procedure, and returns its result */
void start_make_thunk(uint8_t *to, const struct library_entry *entry)
{
    static const uint8_t begin[] = {0x8D, 0x44, 0x24, 0x04, 0x50, 0xE8};
    static const uint8_t end[] = {0x83, 0xC4, 0x04, 0xC3};
    const uint8_t jump = 0xE9;
    uint32_t used = 0;

    if (entry->kind == LIBRARY_CODE) {
        to[0] = jump;
        start_change(to + 1, CHANGE_CALL_X86, (uintptr_t)entry->is.code);
        return;
    }
    bytes_copy(to, begin, sizeof begin);
    used += (uint32_t)sizeof begin;
    bytes_clear(to + used, 4);
    start_change(to + used, CHANGE_CALL_X86,
                 entry->kind == LIBRARY_REAL ? (uintptr_t)entry->is.real
                                             : (uintptr_t)entry->is.word);
    bytes_copy(to + used + 4, end, sizeof end);
}

void start_change(uint8_t *place, enum change_kind kind, uintptr_t to)
{
    if (kind == CHANGE_CALL_X86) {
        bytes_put(place, 4, (uint32_t)(to - ((uintptr_t)place + 4)));
    }
}

/* The processor sees to this itself. */
void start_sync(const void *code, uint32_t size)
{
    (void)code;
    (void)size;
}
