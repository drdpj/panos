/* The library of Pascal programs: how a program begins and ends, and what it says when something
   is wrong. The texts are those of Acorn's library, where it has them. Acorn's also lists the
   variables. */
#include "pascal_library.h"

static void put(const char *text, uint32_t length)
{
    (void)IO_SBlockWrite(&(uint32_t){0}, (stream_t)IO_ErrorStream(), length, text);
}

static void put_text(const char *text)
{
    put(text, String_LengthS(text));
}

static void put_number(uint32_t number)
{
    char text[10];
    uint32_t at = sizeof text;

    do {
        at--;
        text[at] = (char)('0' + (number % 10));
        number /= 10;
    } while (number != 0);
    put(text + at, (uint32_t)sizeof text - at);
}

_Noreturn static void stop(result_t error)
{
    for (;;) {
        library_exit(error); /* this never comes back */
    }
}

static void complain(const char *message, const char *name, uint32_t length)
{
    put_text("\n");
    put_text(message);
    put(name, length);
    put_text("\n");
}

void pascal_fail_with(const char *message, const char *name, uint32_t length)
{
    complain(message, name, length);
    stop(-1);
}

void pascal_fail_file(const char *message, const struct pascal_file *file, result_t error)
{
    complain(message, file->name, file->name_length);
    stop(error);
}

void pascal_fail(const char *message)
{
    pascal_fail_with(message, "", 0);
}

/* native fault: which one, the line of the program, and the procedure's name with its length
   before it. The compiler makes calls of this. The order is that of enum fault in build.h. */
uint32_t pascal_fault(const uint32_t *arguments)
{
    static const char *const messages[] = {
        "Out of range",
        "NIL pointer used",
        "Undefined value in a case",
        "Division by zero",
        "Zero or negative number after mod",
    };
    const char *const name = AT(arguments[2]);

    put_text("\n");
    put_text(arguments[0] < sizeof messages / sizeof *messages ? messages[arguments[0]] : "Error");
    put_text("\nStopped at line ");
    put_number(arguments[1]);
    put_text(" in ");
    put(name + 1, (uint8_t)name[0]);
    put_text("\n");
    stop(-1);
}

uint32_t pascal_init(const uint32_t *arguments)
{
    (void)arguments;
    pascal_finish(); /* there is nothing yet, unless a program before this one was stopped */
    return 0;
}

uint32_t pascal_end(const uint32_t *arguments)
{
    (void)arguments;
    library_exit(0);
    return 0;
}
