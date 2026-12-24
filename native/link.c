/* Joins object files into one. */
#include "run.h"

enum {
    MOST_SYMBOLS_IN_FILE = 8192,
};

static uint32_t numbers[MOST_SYMBOLS_IN_FILE]; /* of this file's symbols, in the whole */
static const char *bad_name;
static const char *all_names[MOST_SYMBOLS_IN_FILE];

void link_start(void)
{
    native_start_memory();
    object_start();
    bad_name = 0;
}

const char *link_name(void)
{
    return bad_name;
}

static void fail(const char *message, const char *name)
{
    if (!native_failure()) {
        bad_name = name;
    }
    native_fail(message);
}

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length]) {
        length++;
    }
    return length;
}

/* Adds a file's symbols. The parts of the file come after those that are there. */
static void add_symbols(const struct object_header *header, const struct symbol *symbols,
                        const char *names)
{
    const uint32_t code = object_code_size();
    const uint32_t data = object_data_size();
    const uint32_t zeros = object_reserve_zeros(header->zero_size);
    const uint32_t starts[] = {
        [SECTION_CODE] = code,
        [SECTION_DATA] = data,
        [SECTION_ZERO] = zeros,
    };

    for (uint32_t i = 0; i < header->symbol_count; i++) {
        const char *const name = names + symbols[i].name;
        const uint32_t length = symbols[i].name != 0 ? length_of(name) : 0;

        numbers[i] = object_symbol((const uint8_t *)name, length);
        all_names[numbers[i]] = length != 0 ? name : 0;
        if (symbols[i].section == SECTION_NONE) {
            continue;
        }
        if (object_is_defined(numbers[i])) {
            fail("it is in more than one file", name);
        }
        object_define(numbers[i], (enum section)symbols[i].section,
                      symbols[i].value + starts[symbols[i].section]);
    }
}

void link_add(const void *file, uint32_t length)
{
    const struct object_header *const header = file;
    const uint8_t *const code = (const uint8_t *)(header + 1);
    const uint8_t *const data = code + header->code_size;
    const struct symbol *const symbols = (const struct symbol *)(data + header->data_size);
    const struct change *const changes = (const struct change *)(symbols + header->symbol_count);
    const char *const names = (const char *)(changes + header->change_count);

    if (length < sizeof *header || header->magic != OBJECT_MAGIC ||
        header->machine != (uint32_t)target_machine || header->version != OBJECT_VERSION) {
        fail("a file isn't native code for this machine", 0);
        return;
    }
    while (object_code_size() % 16 != 0) {
        object_add_code(0);
    }
    object_align_data(8);
    const uint32_t code_start = object_code_size();
    const uint32_t data_start = object_data_size();
    add_symbols(header, symbols, names);
    for (uint32_t i = 0; i < header->code_size; i++) {
        object_add_code(code[i]);
    }
    for (uint32_t i = 0; i < header->data_size; i++) {
        object_add_data(data[i], 1);
    }
    for (uint32_t i = 0; i < header->change_count; i++) {
        const enum section section = (enum section)changes[i].section;

        object_add_change(section,
                          changes[i].offset + (section == SECTION_CODE ? code_start : data_start),
                          numbers[changes[i].symbol], (enum change_kind)changes[i].kind);
    }
}

bool link_finish(void)
{
    bool has_main = false;

    for (uint32_t i = 0; i < object_symbol_count() && !native_failure(); i++) {
        const char *const name = all_names[i];

        if (!name) {
            continue;
        }
        if (object_is_used(i) && !object_is_defined(i) && !library_find(name)) {
            fail("it isn't in any of the files", name);
        }
        has_main |= object_is_defined(i) && length_of(name) == 4 && name[0] == 'm' &&
                    name[1] == 'a' && name[2] == 'i' && name[3] == 'n';
    }
    if (!has_main) {
        fail("no file has main", 0);
    }
    return native_failure() == 0;
}
