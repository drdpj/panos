/* The library of Pascal programs: what is in files. */
#include "pascal_library.h"

/* ---- Opening. The arguments are the variable's address and the size of an element, 0 for text
 * ---- */

uint32_t pascal_reset(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_file_of(arguments[0], arguments[1]);

    pascal_open(file, MODE_READING);
    if (!file->is_text) {
        pascal_load(file); /* the program looks at it without asking */
    }
    return 0;
}

uint32_t pascal_rewrite(const uint32_t *arguments)
{
    pascal_open(pascal_file_of(arguments[0], arguments[1]), MODE_WRITING);
    return 0;
}

/* The variable's address, the address and the length of a name, and the size. The name can have
   spaces after it. */
static const uint32_t *set_name(const uint32_t *arguments, uint32_t *usual)
{
    struct pascal_file *const file = pascal_file_of(arguments[0], arguments[3]);
    const char *const name = AT(arguments[1]);
    uint32_t length = arguments[2] < LONGEST_PASCAL_NAME ? arguments[2] : LONGEST_PASCAL_NAME;

    while (length != 0 && name[length - 1] == ' ') {
        length--;
    }
    pascal_close_file(file);
    file->is_standard = false;
    file->is_temporary = false;
    file->mode = MODE_CLOSED;
    file->name_length = length;
    bytes_copy((uint8_t *)file->name, (const uint8_t *)name, length);
    usual[0] = arguments[0];
    usual[1] = arguments[3];
    return usual;
}

uint32_t pascal_reset_file(const uint32_t *arguments)
{
    uint32_t usual[2];

    return pascal_reset(set_name(arguments, usual));
}

uint32_t pascal_rewrite_file(const uint32_t *arguments)
{
    uint32_t usual[2];

    return pascal_rewrite(set_name(arguments, usual));
}

/* ---- Reading ---- */

/* An end of a line is a space, and the file remembers that. If the last line has no end, it gets
   one. */
static void load_character(struct pascal_file *file)
{
    result_t c = IO_SReadByte(file->stream);

    if (c == '\r' && file->is_console) {
        c = '\n';
    }
    if (c < 0 && !file->is_in_line) {
        file->is_at_end = true;
        return;
    }
    file->is_at_line_end = c < 0 || c == '\n';
    file->is_in_line = !file->is_at_line_end;
    *(uint8_t *)AT(file->buffer) = file->is_at_line_end ? ' ' : (uint8_t)c;
}

void pascal_load(struct pascal_file *file)
{
    uint32_t done = 0;

    if (file->mode != MODE_READING) {
        pascal_fail("RESET required before read access");
    }
    if (file->is_loaded || file->is_at_end) {
        return;
    }
    file->is_loaded = true;
    file->is_at_line_end = false;
    if (file->is_text) {
        load_character(file);
        return;
    }
    (void)IO_SBlockRead(&done, file->stream, file->size, AT(file->buffer));
    file->is_at_end = done < file->size;
}

void pascal_next(struct pascal_file *file)
{
    pascal_load(file);
    if (file->is_at_end) {
        pascal_fail("GET after EOF");
    }
    file->is_loaded = false;
    if (!file->is_text) {
        pascal_load(file);
    }
}

uint32_t pascal_get(const uint32_t *arguments)
{
    pascal_next(pascal_find_file(arguments[0]));
    return 0;
}

/* Makes sure that the buffer of a text has the next character. Returns its address. */
uint32_t pascal_safety(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_find_file(arguments[0]);

    if (file->mode != MODE_WRITING) {
        pascal_load(file);
        if (file->is_at_end) {
            pascal_fail("GET after EOF");
        }
    }
    return file->buffer;
}

uint32_t pascal_eof(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_find_file(arguments[0]);

    if (file->mode == MODE_WRITING) {
        return 1;
    }
    pascal_load(file);
    return file->is_at_end;
}

uint32_t pascal_eoln(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_find_file(arguments[0]);

    pascal_load(file);
    if (file->is_at_end) {
        pascal_fail("EOLN invalid at EOF");
    }
    return file->is_at_line_end;
}

/* ---- Writing ---- */

static void put_bytes(struct pascal_file *file, const void *bytes, uint32_t length)
{
    if (file->mode != MODE_WRITING) {
        pascal_fail("REWRITE required before write access");
    }
    const result_t result = IO_SBlockWrite(&(uint32_t){0}, file->stream, length, bytes);
    if (result < 0) {
        pascal_fail_file("Can't write to ", file, result);
    }
}

void pascal_put_character(struct pascal_file *file, char c)
{
    put_bytes(file, &c, 1);
    file->is_in_line = c != '\n';
}

uint32_t pascal_put(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_find_file(arguments[0]);

    if (file->is_text) {
        pascal_put_character(file, *(const char *)AT(file->buffer));
    } else {
        put_bytes(file, AT(file->buffer), file->size);
    }
    return 0;
}

uint32_t pascal_page(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_find_file(arguments[0]);

    if (file->is_in_line) {
        pascal_put_character(file, '\n');
    }
    pascal_put_character(file, '\f');
    file->is_in_line = false;
    return 0;
}
