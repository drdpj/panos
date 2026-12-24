/* The library of Pascal programs: its names, memory, sets, and what isn't in the other files. */
#include "pascal_library.h"

#define WORD_ENTRY(name, function) {name, LIBRARY_WORD, {.word = pascal_##function}},
#define REAL_ENTRY(name, function) {name, LIBRARY_REAL, {.real = pascal_##function}},

const struct library_entry *pascal_find(const char *name)
{
    static const struct library_entry entries[] = {
        PASCAL_WORDS(WORD_ENTRY) PANOS_WORDS(WORD_ENTRY) PASCAL_REALS(REAL_ENTRY)
        /* These are the same as in C. */
        {"MD_ATAN", LIBRARY_REAL, {.real = lib_atan}},
        {"MD_COS", LIBRARY_REAL, {.real = lib_cos}},
        {"MD_EXP", LIBRARY_REAL, {.real = lib_exp}},
        {"MD_SIN", LIBRARY_REAL, {.real = lib_sin}},
    };

    return library_search(entries, sizeof entries / sizeof *entries, name);
}

/* ---- Memory ---- */

uint32_t pascal_new(const uint32_t *arguments)
{
    const address_t address = library_allocate(arguments[0]);

    if (address == 0) {
        pascal_fail("Not enough store");
    }
    bytes_clear(AT(address), arguments[0]); /* there may be a file in it, which must be 0 */
    return address;
}

uint32_t pascal_dispose_value(const uint32_t *arguments)
{
    if (arguments[0] == 0) {
        pascal_fail("Disposing NIL pointer");
    }
    return lib_free(arguments);
}

/* This has the address of the pointer. Acorn's leaves the pointer as it was. */
uint32_t pascal_dispose(const uint32_t *arguments)
{
    return pascal_dispose_value(AT(arguments[0]));
}

/* native copy: to, from, how many bytes */
uint32_t pascal_copy(const uint32_t *arguments)
{
    bytes_copy(AT(arguments[0]), AT(arguments[1]), arguments[2]);
    return 0;
}

/* native order: compares some bytes. Returns -1, 0 or 1. */
uint32_t pascal_order(const uint32_t *arguments)
{
    const uint8_t *const a = AT(arguments[0]);
    const uint8_t *const b = AT(arguments[1]);

    for (uint32_t i = 0; i < arguments[2]; i++) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? (uint32_t)-1 : 1;
        }
    }
    return 0;
}

/* ---- Numbers ---- */

/* Cuts off the fraction. */
static uint32_t to_integer(double number)
{
    const double limit = 2147483648.0;

    if (!(number > -limit && number < limit)) {
        pascal_fail("Real overflow");
    }
    return (uint32_t)(int32_t)number;
}

uint32_t pascal_trunc(const uint32_t *arguments)
{
    return to_integer(library_real(arguments));
}

/* native round: to the nearest whole number. A half goes away from 0. */
uint32_t pascal_round(const uint32_t *arguments)
{
    const double number = library_real(arguments);

    return to_integer(number < 0 ? number - 0.5 : number + 0.5);
}

double pascal_ln(const uint32_t *arguments)
{
    if (!(library_real(arguments) > 0)) {
        pascal_fail("Zero or negative argument for logarithm");
    }
    return lib_log(arguments);
}

double pascal_sqrt(const uint32_t *arguments)
{
    if (library_real(arguments) < 0) {
        pascal_fail("Negative argument for square root");
    }
    return lib_sqrt(arguments);
}

/* ---- Sets ---- */

enum {
    SET_WORDS = 8,
    SET_BITS = 256,
};

/* The set, and the first and the last element. */
uint32_t pascal_set_add(const uint32_t *arguments)
{
    uint32_t *const set = AT(arguments[0]);
    const int32_t first = (int32_t)arguments[1];
    const int32_t last = (int32_t)arguments[2];

    if (first > last) {
        return 0; /* nothing is in that range */
    }
    if (first < 0 || last >= SET_BITS) {
        pascal_fail("A set can't have that element");
    }
    for (int32_t i = first; i <= last; i++) {
        set[i / 32] |= 1u << (i % 32);
    }
    return 0;
}

/* The first set gets the result of the others. */
uint32_t pascal_set_join(const uint32_t *arguments)
{
    uint32_t *const a = AT(arguments[0]);
    const uint32_t *const b = AT(arguments[1]);

    for (uint32_t i = 0; i < SET_WORDS; i++) {
        a[i] |= b[i];
    }
    return 0;
}

uint32_t pascal_set_common(const uint32_t *arguments)
{
    uint32_t *const a = AT(arguments[0]);
    const uint32_t *const b = AT(arguments[1]);

    for (uint32_t i = 0; i < SET_WORDS; i++) {
        a[i] &= b[i];
    }
    return 0;
}

uint32_t pascal_set_remove(const uint32_t *arguments)
{
    uint32_t *const a = AT(arguments[0]);
    const uint32_t *const b = AT(arguments[1]);

    for (uint32_t i = 0; i < SET_WORDS; i++) {
        a[i] &= ~b[i];
    }
    return 0;
}

/* Whether all of the first set is in the second. */
uint32_t pascal_set_within(const uint32_t *arguments)
{
    const uint32_t *const a = AT(arguments[0]);
    const uint32_t *const b = AT(arguments[1]);
    uint32_t others = 0;

    for (uint32_t i = 0; i < SET_WORDS; i++) {
        others |= a[i] & ~b[i];
    }
    return others == 0;
}
