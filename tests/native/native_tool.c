/* The compiler for native code, as an ordinary program.

   usage: native_tool ICODE OBJECT [CODE]     CODE is a file for just the machine code */
#include "../../native/icode.h"
#include "../../native/object.h"
#include <stdio.h>
#include <stdlib.h>

enum {
    MOST_BYTES = 4 * 1024 * 1024,
};

static uint8_t input[MOST_BYTES];
static uint8_t output[MOST_BYTES];

static bool save(const char *name, const uint8_t *bytes, size_t size)
{
    FILE *const file = fopen(name, "wb");

    if (!file) {
        return false;
    }
    const bool is_good = fwrite(bytes, 1, size, file) == size;
    return fclose(file) == 0 && is_good;
}

int main(int count, char **arguments)
{
    if (count < 3) {
        (void)fprintf(stderr, "usage: native_tool ICODE OBJECT [CODE]\n");
        return EXIT_FAILURE;
    }
    FILE *const file = fopen(arguments[1], "rb");
    if (!file) {
        perror(arguments[1]);
        return EXIT_FAILURE;
    }
    const size_t size = fread(input, 1, sizeof input, file);
    (void)fclose(file);
    if (!native_compile(input, (uint32_t)size)) {
        (void)fprintf(stderr, "%s, line %u: %s\n", arguments[1], (unsigned)icode_line(),
                      native_failure());
        return EXIT_FAILURE;
    }
    object_write(output);
    if (!save(arguments[2], output, object_file_size()) ||
        (count > 3 &&
         !save(arguments[3], output + sizeof(struct object_header), object_code_size()))) {
        perror("the object");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
