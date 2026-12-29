/* The names of what is in the C library. Pascal's are in pascal_library.c. */
#include "pascal_library.h"
#include "../programs/running.h"

#define WORD_ENTRY(name) {#name, LIBRARY_WORD, {.word = lib_##name}},
#define REAL_ENTRY(name) {#name, LIBRARY_REAL, {.real = lib_##name}},

static const struct library_entry entries[] = {
    LIBRARY_WORDS(WORD_ENTRY) LIBRARY_REALS(REAL_ENTRY)
    /* These have other names in C than here. */
    {"_filbuf", LIBRARY_WORD, {.word = lib_filbuf}},
    {"_flsbuf", LIBRARY_WORD, {.word = lib_flsbuf}},
    {"_monitor", LIBRARY_WORD, {.word = lib_monitor}},
    {"_exit", LIBRARY_WORD, {.word = lib_exit}},
    {"_cleanup", LIBRARY_WORD, {.word = lib_cleanup}},
    {"_doprnt", LIBRARY_WORD, {.word = lib_doprnt}},
    {"_doscan", LIBRARY_WORD, {.word = lib_doscan}},
    {"abort", LIBRARY_WORD, {.word = lib_exit}},
    {"cfree", LIBRARY_WORD, {.word = lib_free}},
    {"strlen", LIBRARY_WORD, {.word = lib_strlen}},
    {"atol", LIBRARY_WORD, {.word = lib_atoi}},
    {"strchr", LIBRARY_WORD, {.word = lib_index}},
    {"strrchr", LIBRARY_WORD, {.word = lib_rindex}},
    {"setjmp", LIBRARY_CODE, {.code = start_set_jump}},
    {"longjmp", LIBRARY_CODE, {.code = start_take_jump}},
#ifdef __arm__
    /* The first Pi's processor can't divide, so the compiler asks for these. */
    {"native divide", LIBRARY_CODE, {.code = start_divide}},
    {"native divide unsigned", LIBRARY_CODE, {.code = start_divide_unsigned}},
#endif
    {"_iob", LIBRARY_DATA, {.offset = __builtin_offsetof(struct library_data, files)}},
    {"errno", LIBRARY_DATA, {.offset = __builtin_offsetof(struct library_data, error)}},
    {"_argc", LIBRARY_DATA, {.offset = __builtin_offsetof(struct library_data, argument_count)}},
    {"_argv", LIBRARY_DATA, {.offset = __builtin_offsetof(struct library_data, arguments)}},
    /* math.h has this, though Acorn's library doesn't. It is given a record of two numbers. */
    {"cabs", LIBRARY_REAL, {.real = lib_hypot}},
};

const struct library_entry *library_search(const struct library_entry *list, uint32_t count,
                                           const char *name)
{
    for (uint32_t i = 0; i < count; i++) {
        const char *const own = list[i].name;
        uint32_t at = 0;

        while (own[at] && own[at] == name[at]) {
            at++;
        }
        if (own[at] == name[at]) {
            return &list[i];
        }
    }
    return 0;
}

/* A procedure for Pascal, or one of Panos's own. A C program declares those with "asm", and gives
   them the same arguments as any other program does. The result is only good until the next call.
 */
static const struct library_entry *find_other(const char *name)
{
    static struct library_entry of_panos = {.kind = LIBRARY_WORD};
    const struct library_entry *const entry = pascal_find(name);

    of_panos.name = name;
    of_panos.is.word = running_find_procedure(name);
    return entry || !of_panos.is.word ? entry : &of_panos;
}

const struct library_entry *library_find(const char *name)
{
    const struct library_entry *const entry =
        library_search(entries, sizeof entries / sizeof *entries, name);

    return entry ? entry : find_other(name);
}
