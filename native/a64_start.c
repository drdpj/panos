/* AArch64: what a native program needs when it is loaded. */
#include "run.h"

enum {
    WORD = 4,
};

static uint8_t *put(uint8_t *to, uint32_t instruction)
{
    bytes_put(to, WORD, instruction);
    return to + WORD;
}

/* Calls the procedure with the address of the arguments. It returns by itself, to the program, and
   a real result is where native code wants it. The address of the procedure comes after the code.
 */
void start_make_thunk(uint8_t *to, const struct library_entry *entry)
{
    uintptr_t address = (uintptr_t)entry->is.word;

    if (entry->kind == LIBRARY_REAL) {
        address = (uintptr_t)entry->is.real;
    } else if (entry->kind == LIBRARY_CODE) {
        address = (uintptr_t)entry->is.code;
    }
    to = put(to, 0x58000090); /* ldr x16, what is 16 bytes further */
    if (entry->kind == LIBRARY_CODE) {
        to = put(to, 0xD503201F); /* nothing */
    } else {
        to = put(to, 0x910003E0); /* mov x0, sp */
    }
    to = put(to, 0xD61F0200); /* go to x16 */
    to = put(to, 0xD503201F);
    to = put(to, (uint32_t)address);
    (void)put(to, (uint32_t)((uint64_t)address >> 32));
}

void start_change(uint8_t *place, enum change_kind kind, uintptr_t to)
{
    if (kind == CHANGE_CALL_A64) {
        const uint32_t distance = (uint32_t)((to - (uintptr_t)place) >> 2) & 0x3FFFFFF;

        bytes_put(place, WORD, bytes_get(place, WORD) | distance);
    } else if (kind == CHANGE_WORD_A64) {
        const uint32_t low = bytes_get(place, WORD);
        const uint32_t high = bytes_get(place + WORD, WORD);
        const uint32_t more = (low >> 5 & 0xFFFF) | (high >> 5 & 0xFFFF) << 16;
        const uint32_t whole = more + ADDRESS_OF(to);
        const uint32_t bits = 0xFFFFu << 5;

        bytes_put(place, WORD, (low & ~bits) | (whole & 0xFFFF) << 5);
        bytes_put(place + WORD, WORD, (high & ~bits) | (whole >> 16) << 5);
    }
}

/* The code is in the cache for data. It must go to memory, and what the other cache has must go. */
void start_sync(const void *code, uint32_t size)
{
    enum {
        LINE = 64,
    };

    for (uint32_t i = 0; i < size + LINE; i += LINE) {
        __asm__ volatile("dc cvau, %0" : : "r"((uintptr_t)code + i) : "memory");
    }
    __asm__ volatile("dsb ish\n\tic iallu\n\tdsb ish\n\tisb" : : : "memory");
}
