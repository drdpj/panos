/* 32-bit ARM: what a native program needs when it is loaded. */
#include "run.h"

enum {
    WORD = 4,
};

/* Puts instructions in order, and returns where the next goes. */
static uint8_t *put(uint8_t *to, uint32_t instruction)
{
    bytes_put(to, WORD, instruction);
    return to + WORD;
}

/* Gives the address of the arguments, calls the procedure, and moves a real result to where native
   code wants it. The address of the procedure comes after the code. A native program's stack is at
   a multiple of 4, and compilers rely on 8 in the procedures here. */
void start_make_thunk(uint8_t *to, const struct library_entry *entry)
{
    if (entry->kind == LIBRARY_CODE) {
        to = put(to, 0xE51FF004); /* go to the address that follows */
        (void)put(to, (uint32_t)(uintptr_t)entry->is.code);
        return;
    }
    const bool is_real = entry->kind == LIBRARY_REAL;
    to = put(to, 0xE92D4010);                        /* push {r4, lr} */
    to = put(to, 0xE28D0008);                        /* add r0, sp, #8 */
    to = put(to, 0xE1A0400D);                        /* mov r4, sp */
    to = put(to, 0xE3CDD007);                        /* bic sp, sp, #7 */
    to = put(to, 0xE59FC00C);                        /* ldr r12, the last word */
    to = put(to, 0xE12FFF3C);                        /* blx r12 */
    to = put(to, 0xE1A0D004);                        /* mov sp, r4 */
    to = put(to, is_real ? 0xEC410B10 : 0xE1A00000); /* vmov d0, r0, r1, or nothing */
    to = put(to, 0xE8BD8010);                        /* pop {r4, pc} */
    (void)put(to,
              is_real ? (uint32_t)(uintptr_t)entry->is.real : (uint32_t)(uintptr_t)entry->is.word);
}

void start_change(uint8_t *place, enum change_kind kind, uintptr_t to)
{
    if (kind == CHANGE_CALL_ARM) {
        const uint32_t distance = ((uint32_t)(to - ((uintptr_t)place + 8)) >> 2) & 0xFFFFFF;

        bytes_put(place, WORD, bytes_get(place, WORD) | distance);
    }
}

/* The code is in the cache for data. It must go to memory, and what the other cache has must go. */
void start_sync(const void *code, uint32_t size)
{
    enum {
        LINE = 32,
    };

    for (uint32_t i = 0; i < size + LINE; i += LINE) {
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" : : "r"((uintptr_t)code + i) : "memory");
    }
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4\n\t"
                     "mcr p15, 0, %0, c7, c5, 0\n\t"
                     "mcr p15, 0, %0, c7, c5, 4"
                     :
                     : "r"(0)
                     : "memory");
}
