/* The C library: files, by lines and blocks. */
#include "library.h"
#include "../panos/file.h"

uint32_t lib_fgetc(const uint32_t *arguments)
{
    return (uint32_t)library_get(library_file(arguments[0]));
}

uint32_t lib_getchar(const uint32_t *arguments)
{
    (void)arguments;
    return (uint32_t)library_get(&library_data->files[0]);
}

uint32_t lib_fputc(const uint32_t *arguments)
{
    library_put(library_file(arguments[1]), arguments[0]);
    return arguments[0] & 0xFF;
}

uint32_t lib_putchar(const uint32_t *arguments)
{
    library_put(&library_data->files[1], arguments[0]);
    return arguments[0] & 0xFF;
}

uint32_t lib_ungetc(const uint32_t *arguments)
{
    library_unget(library_file(arguments[1]), (int32_t)arguments[0]);
    return arguments[0];
}

/* Reads a line. The new line at its end is kept or not. */
static uint32_t get_line(struct library_file *file, uint32_t to, uint32_t most, bool keep)
{
    char *const text = library_text(to);
    uint32_t length = 0;
    int32_t c = 0;

    while (length + 1 < most) {
        c = library_get(file);
        if (c == NO_CHARACTER || (c == '\n' && !keep)) {
            break;
        }
        text[length] = (char)c;
        length++;
        if (c == '\n') {
            break;
        }
    }
    text[length] = 0;
    return length == 0 && c == NO_CHARACTER ? 0 : to;
}

uint32_t lib_fgets(const uint32_t *arguments)
{
    return get_line(library_file(arguments[2]), arguments[0], arguments[1], true);
}

uint32_t lib_gets(const uint32_t *arguments)
{
    return get_line(&library_data->files[0], arguments[0], UINT32_MAX, false);
}

static void put_text(struct library_file *file, const char *text)
{
    for (; *text; text++) {
        library_put(file, (uint8_t)*text);
    }
}

uint32_t lib_fputs(const uint32_t *arguments)
{
    put_text(library_file(arguments[1]), library_text(arguments[0]));
    return 0;
}

uint32_t lib_puts(const uint32_t *arguments)
{
    put_text(&library_data->files[1], library_text(arguments[0]));
    library_put(&library_data->files[1], '\n');
    return 0;
}

uint32_t lib_perror(const uint32_t *arguments)
{
    struct library_file *const errors = &library_data->files[2];

    put_text(errors, library_text(arguments[0]));
    put_text(errors, library_data->error != 0 ? ": it failed\n" : ": no error\n");
    return 0;
}

uint32_t lib_fread(const uint32_t *arguments)
{
    struct library_file *const file = library_file(arguments[3]);
    uint8_t *const to = AT(arguments[0]);
    const uint32_t bytes = arguments[1] * arguments[2];

    for (uint32_t i = 0; i < bytes; i++) {
        const int32_t c = library_get(file);

        if (c == NO_CHARACTER) {
            return i / arguments[1];
        }
        to[i] = (uint8_t)c;
    }
    return arguments[2];
}

uint32_t lib_fwrite(const uint32_t *arguments)
{
    struct library_file *const file = library_file(arguments[3]);
    const uint8_t *const from = AT(arguments[0]);

    for (uint32_t i = 0; i < arguments[1] * arguments[2]; i++) {
        library_put(file, from[i]);
    }
    return (file->flags & FILE_FAILED) != 0 ? 0 : arguments[2];
}

uint32_t lib_getw(const uint32_t *arguments)
{
    uint32_t word = 0;

    for (uint32_t i = 0; i < 4; i++) {
        word |= ((uint32_t)library_get(library_file(arguments[0])) & 0xFF) << (8 * i);
    }
    return word;
}

uint32_t lib_putw(const uint32_t *arguments)
{
    for (uint32_t i = 0; i < 4; i++) {
        library_put(library_file(arguments[1]), arguments[0] >> (8 * i) & 0xFF);
    }
    return arguments[0];
}

/* The buffers are the library's own. */
uint32_t lib_setbuf(const uint32_t *arguments)
{
    (void)arguments;
    return 0;
}

uint32_t lib_unlink(const uint32_t *arguments)
{
    return File_DeleteFile(library_text(arguments[0]), lib_strlen(arguments)) < 0
               ? (uint32_t)NO_CHARACTER
               : 0;
}
