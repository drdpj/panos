/* An ordinary program here has 64-bit code, so it can't run the native programs that are made for
   x86. It can still make them. */
#include "../../native/run.h"

void start_make_thunk(uint8_t *to, const struct library_entry *entry)
{
    (void)to;
    (void)entry;
}

void start_change(uint8_t *place, enum change_kind kind, uintptr_t to)
{
    (void)place;
    (void)kind;
    (void)to;
}

void start_sync(const void *code, uint32_t size)
{
    (void)code;
    (void)size;
}

int32_t start_enter(uintptr_t entry, uintptr_t stack, uint32_t count, uint32_t list)
{
    (void)entry;
    (void)stack;
    (void)count;
    (void)list;
    return -1;
}

void start_set_jump(void)
{
}

void start_take_jump(void)
{
}
