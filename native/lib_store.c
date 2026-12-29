/* The C library: memory, how a program ends, and running others. */
#include "library.h"
#include "../panos/program.h"

struct library_data *library_data;

char *library_text(uint32_t address)
{
    return AT(address);
}

double library_real(const uint32_t *arguments)
{
    double number;

    bytes_copy((uint8_t *)&number, (const uint8_t *)arguments, sizeof number);
    return number;
}

/* ---- Memory. Panos gives back what a program still has when it ends ---- */

/* The size is kept in front, for realloc. */
enum {
    BEFORE = 8,
};

address_t library_allocate(uint32_t size)
{
    address_t address = 0;

    if (size > INT32_MAX - BEFORE || Store_Allocate(&address, (int32_t)(size + BEFORE)) < 0) {
        return 0;
    }
    *(uint32_t *)AT(address) = size;
    return address + BEFORE;
}

uint32_t lib_malloc(const uint32_t *arguments)
{
    return library_allocate(arguments[0]);
}

uint32_t lib_calloc(const uint32_t *arguments)
{
    const uint32_t size = arguments[0] * arguments[1];
    const address_t address = library_allocate(size);

    if (address != 0) {
        bytes_clear(AT(address), size);
    }
    return address;
}

uint32_t lib_free(const uint32_t *arguments)
{
    if (arguments[0] != 0) {
        (void)Store_Deallocate(arguments[0] - BEFORE);
    }
    return 0;
}

uint32_t lib_realloc(const uint32_t *arguments)
{
    const address_t address = library_allocate(arguments[1]);

    if (address != 0 && arguments[0] != 0) {
        const uint32_t old_size = *(const uint32_t *)AT(arguments[0] - BEFORE);

        bytes_copy(AT(address), AT(arguments[0]),
                   old_size < arguments[1] ? old_size : arguments[1]);
        (void)lib_free(arguments);
    }
    return address;
}

/* ---- The end ---- */

void library_exit(int32_t result)
{
    Program_Stop(result);
}

uint32_t lib_exit(const uint32_t *arguments)
{
    library_exit((int32_t)arguments[0]);
    return 0;
}

/* Writes a message as an error, and ends the program. */
static void complain(const char *text, int32_t result)
{
    for (; *text; text++) {
        library_put(&library_data->files[2], (uint8_t)*text);
    }
    library_exit(result);
}

/* The macro in assert.h uses this. Acorn's writes the values of the variables too, if the program
   was compiled for that. */
uint32_t lib_monitor(const uint32_t *arguments)
{
    (void)arguments;
    complain("\nAssertion failed\n\n", -1);
    return 0;
}

/* For a program without assert.h. */
uint32_t lib_assert(const uint32_t *arguments)
{
    if (arguments[0] == 0) {
        complain("assertion failed\n", 1);
    }
    return 0;
}

/* Gives a line to Panos, as if it were typed. */
uint32_t lib_system(const uint32_t *arguments)
{
    const char *const line = library_text(arguments[0]);
    uint32_t length = 0;
    uint32_t end = 0;

    while (line[length]) {
        length++;
    }
    while (end < length && line[end] != ' ') {
        end++;
    }
    return (uint32_t)Program_Invoke(line, end, line + end, length - end);
}

uint32_t lib_getenv(const uint32_t *arguments)
{
    enum {
        LONGEST = 256,
    };

    const char *const name = library_text(arguments[0]);
    char value[LONGEST];
    uint32_t length = 0;

    if (GlobalString_GetGlobalString(value, sizeof value, &length, name, lib_strlen(arguments)) <
        0) {
        return 0;
    }
    const address_t address = library_allocate(length + 1);
    if (address != 0) {
        bytes_copy(AT(address), (const uint8_t *)value, length);
        *(char *)AT(address + length) = 0;
    }
    return address;
}
