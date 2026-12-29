/* The C library: how a program begins. As Acorn's does, this gives the program's line to Panos with
   the key "ARGS/L". So every program obeys what Panos offers to all of them: -input, -output,
   -error, -control, -help and -identify. What is left becomes argv.

   A Pascal program isn't given argv, and pascal_open.c works out its line. */
#include "library.h"
#include "../panos/decode_arg.h"
#include "../panos/program.h"
#include "../panos/programs.h"

enum {
    LONGEST_LINE = 1024,
};

struct library_line library_line;

/* For -help. The library knows nothing about the program. */
static void no_help(void)
{
}

static uint32_t copy_text(const char *text, uint32_t length)
{
    const address_t copy = library_allocate(length + 1);

    if (copy != 0) {
        bytes_copy(AT(copy), (const uint8_t *)text, length);
        *(char *)AT(copy + length) = 0;
    }
    return copy;
}

static void add_argument(const char *text, uint32_t length)
{
    if (library_data->argument_count < MOST_ARGUMENTS) {
        library_data->arguments[library_data->argument_count] = copy_text(text, length);
        library_data->argument_count++;
    }
}

/* Each word is an argument. Quotes mean nothing here. */
static void add_words(const char *line, uint32_t length)
{
    uint32_t at = 0;

    while (at < length) {
        const uint32_t start = at;

        while (at < length && (uint8_t)line[at] > ' ') {
            at++;
        }
        if (at != start) {
            add_argument(line + start, at - start);
        }
        at++;
    }
}

/* Ends the program with an error. */
static void check(result_t result)
{
    if (result < 0) {
        library_exit(result);
    }
}

static void take_arguments(void)
{
    static const char keys[] = "ARGS/L";
    static const char name[] = "ARGS";
    const uint32_t name_length = sizeof name - 1;
    char line[LONGEST_LINE];
    address_t decoded = 0;
    uint32_t count = 0;

    check(DecodeArg_ArgumentInit(&decoded, keys, sizeof keys - 1, true, true, "", 0,
                                 program_runner->own_procedure(no_help)));
    check(DecodeArg_GetNumberOfValues(&count, name, name_length, decoded));
    for (uint32_t i = 1; i <= count; i++) {
        uint32_t length = 0;

        check(DecodeArg_GetStringArg(line, sizeof line, &length, name, name_length, i, decoded));
        add_words(line, length);
    }
    check(DecodeArg_DecodeEnd(decoded));
}

void library_start(struct library_data *data, const struct program_request *request, bool is_pascal)
{
    library_data = data;
    library_line = (struct library_line){request->arguments.text, request->arguments.count};
    add_argument(request->name.text, request->name.count);
    if (!is_pascal) {
        take_arguments();
    }
    library_start_files();
}
