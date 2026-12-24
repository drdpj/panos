/* Making an object file. */
#include "object.h"
#include "target.h"

enum {
    MOST_CODE = 1024 * 1024,
    MOST_DATA = 1024 * 1024,
    MOST_SYMBOLS = 8192,
    MOST_CHANGES = 65536,
    MOST_NAMES = 128 * 1024,
};

static uint8_t code[MOST_CODE];
static uint32_t code_size;
static uint8_t data[MOST_DATA];
static uint32_t data_size;
static uint32_t zero_size;
static struct symbol symbols[MOST_SYMBOLS];
static bool is_used[MOST_SYMBOLS]; /* some place needs it */
static uint32_t symbol_count;
static struct change changes[MOST_CHANGES];
static uint32_t change_count;
static char names[MOST_NAMES];
static uint32_t name_size;

void object_start(void)
{
    code_size = 0;
    data_size = 0;
    zero_size = 0;
    symbol_count = 0;
    change_count = 0;
    name_size = 1; /* 0 means that there is no name */
}

/* ---- Symbols ---- */

static bool has_name(const struct symbol *symbol, const uint8_t *name, uint32_t length)
{
    const char *const own = names + symbol->name;

    if (symbol->name == 0) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (own[i] != (char)name[i]) {
            return false;
        }
    }
    return own[length] == 0;
}

uint32_t object_symbol(const uint8_t *name, uint32_t length)
{
    for (uint32_t i = 0; length != 0 && i < symbol_count; i++) {
        if (has_name(&symbols[i], name, length)) {
            return i;
        }
    }
    if (symbol_count == MOST_SYMBOLS || length >= MOST_NAMES - name_size) {
        native_fail("the program has too many names");
        return 0;
    }
    is_used[symbol_count] = false;
    symbols[symbol_count] = (struct symbol){.name = length != 0 ? name_size : 0};
    for (uint32_t i = 0; i < length; i++) {
        names[name_size + i] = (char)name[i];
    }
    if (length != 0) {
        name_size += length;
        names[name_size] = 0;
        name_size++;
    }
    symbol_count++;
    return symbol_count - 1;
}

void object_define(uint32_t symbol, enum section section, uint32_t value)
{
    symbols[symbol].section = section;
    symbols[symbol].value = value;
}

bool object_symbol_is(uint32_t symbol, const char *name)
{
    const char *const own = names + symbols[symbol].name;
    uint32_t i = 0;

    while (own[i] && own[i] == name[i]) {
        i++;
    }
    return symbols[symbol].name != 0 && own[i] == name[i];
}

bool object_is_defined(uint32_t symbol)
{
    return symbols[symbol].section != SECTION_NONE;
}

bool object_is_used(uint32_t symbol)
{
    return is_used[symbol];
}

uint32_t object_symbol_count(void)
{
    return symbol_count;
}

/* ---- Code ---- */

uint32_t object_code_size(void)
{
    return code_size;
}

void object_add_code(uint8_t byte)
{
    if (code_size == MOST_CODE) {
        native_fail("the program has too much code");
        code_size = 0;
    }
    code[code_size] = byte;
    code_size++;
}

void object_add_code_word(uint32_t word)
{
    for (uint32_t i = 0; i < 4; i++) {
        object_add_code((uint8_t)(word >> (8 * i)));
    }
}

uint32_t object_get_code(uint32_t offset)
{
    return code[offset] | (uint32_t)code[offset + 1] << 8 | (uint32_t)code[offset + 2] << 16 |
           (uint32_t)code[offset + 3] << 24;
}

void object_put_code(uint32_t offset, uint32_t word)
{
    for (uint32_t i = 0; i < 4; i++) {
        code[offset + i] = (uint8_t)(word >> (8 * i));
    }
}

/* ---- Data ---- */

uint32_t object_data_size(void)
{
    return data_size;
}

void object_add_data(uint32_t value, uint32_t bytes)
{
    if (bytes > MOST_DATA - data_size) {
        native_fail("the program has too much data");
        data_size = 0;
    }
    for (uint32_t i = 0; i < bytes; i++) {
        data[data_size + i] = i < 4 ? (uint8_t)(value >> (8 * i)) : 0;
    }
    data_size += bytes;
}

void object_align_data(uint32_t alignment)
{
    while (data_size % alignment != 0) {
        object_add_data(0, 1);
    }
}

uint32_t object_reserve_zeros(uint32_t bytes)
{
    const uint32_t start = zero_size;

    zero_size += (bytes + 7) / 8 * 8;
    return start;
}

void object_add_change(enum section section, uint32_t offset, uint32_t symbol,
                       enum change_kind kind)
{
    if (change_count == MOST_CHANGES) {
        native_fail("the program uses too many names");
        change_count = 0;
    }
    is_used[symbol] = true;
    changes[change_count] = (struct change){section, offset, symbol, kind};
    change_count++;
}

/* ---- The file ---- */

static struct object_header make_header(void)
{
    return (struct object_header){
        .magic = OBJECT_MAGIC,
        .version = OBJECT_VERSION,
        .machine = target_machine,
        .code_size = (code_size + 3) / 4 * 4,
        .data_size = (data_size + 7) / 8 * 8,
        .zero_size = zero_size,
        .symbol_count = symbol_count,
        .change_count = change_count,
        .name_size = name_size,
    };
}

uint32_t object_file_size(void)
{
    const struct object_header header = make_header();

    return (uint32_t)(sizeof header + (symbol_count * sizeof *symbols) +
                      (change_count * sizeof *changes)) +
           header.code_size + header.data_size + name_size;
}

/* Copies some bytes, and returns where the next go. "room" is how many bytes they take up. */
static uint8_t *put(uint8_t *to, const void *from, uint32_t size, uint32_t room)
{
    const uint8_t *const bytes = from;

    for (uint32_t i = 0; i < room; i++) {
        to[i] = i < size ? bytes[i] : 0;
    }
    return to + room;
}

void object_write(uint8_t *to)
{
    const struct object_header header = make_header();
    const uint32_t symbols_size = symbol_count * (uint32_t)sizeof *symbols;
    const uint32_t changes_size = change_count * (uint32_t)sizeof *changes;

    to = put(to, &header, sizeof header, sizeof header);
    to = put(to, code, code_size, header.code_size);
    to = put(to, data, data_size, header.data_size);
    to = put(to, symbols, symbols_size, symbols_size);
    to = put(to, changes, changes_size, changes_size);
    (void)put(to, names, name_size, name_size);
}
