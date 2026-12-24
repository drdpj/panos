/* The C library: texts and characters. */
#include "library.h"

static char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

uint32_t lib_strlen(const uint32_t *arguments)
{
    const char *const text = library_text(arguments[0]);
    uint32_t length = 0;

    while (text[length]) {
        length++;
    }
    return length;
}

static uint32_t copy(char *to, const char *from, uint32_t most, bool fill)
{
    uint32_t i = 0;

    for (; i < most && from[i]; i++) {
        to[i] = from[i];
    }
    if (fill) {
        for (uint32_t j = i; j < most; j++) {
            to[j] = 0;
        }
    } else if (i < most || most == UINT32_MAX) {
        to[i] = 0;
    }
    return i;
}

uint32_t lib_strcpy(const uint32_t *arguments)
{
    (void)copy(library_text(arguments[0]), library_text(arguments[1]), UINT32_MAX, false);
    return arguments[0];
}

uint32_t lib_strncpy(const uint32_t *arguments)
{
    (void)copy(library_text(arguments[0]), library_text(arguments[1]), arguments[2], true);
    return arguments[0];
}

uint32_t lib_strcat(const uint32_t *arguments)
{
    char *const end = library_text(arguments[0]) + lib_strlen(arguments);

    (void)copy(end, library_text(arguments[1]), UINT32_MAX, false);
    return arguments[0];
}

uint32_t lib_strncat(const uint32_t *arguments)
{
    char *const end = library_text(arguments[0]) + lib_strlen(arguments);
    const uint32_t length = copy(end, library_text(arguments[1]), arguments[2], false);

    end[length] = 0;
    return arguments[0];
}

static int32_t compare(const char *a, const char *b, uint32_t most)
{
    for (uint32_t i = 0; i < most; i++) {
        if (a[i] != b[i]) {
            return (int32_t)(uint8_t)a[i] - (uint8_t)b[i];
        }
        if (!a[i]) {
            break;
        }
    }
    return 0;
}

uint32_t lib_strcmp(const uint32_t *arguments)
{
    return (uint32_t)compare(library_text(arguments[0]), library_text(arguments[1]), UINT32_MAX);
}

uint32_t lib_strncmp(const uint32_t *arguments)
{
    return (uint32_t)compare(library_text(arguments[0]), library_text(arguments[1]), arguments[2]);
}

uint32_t lib_index(const uint32_t *arguments)
{
    const char *const text = library_text(arguments[0]);

    for (uint32_t i = 0;; i++) {
        if (text[i] == (char)arguments[1]) {
            return arguments[0] + i;
        }
        if (!text[i]) {
            return 0;
        }
    }
}

uint32_t lib_rindex(const uint32_t *arguments)
{
    const char *const text = library_text(arguments[0]);

    for (uint32_t i = lib_strlen(arguments) + 1; i > 0; i--) {
        if (text[i - 1] == (char)arguments[1]) {
            return arguments[0] + i - 1;
        }
    }
    return 0;
}

uint32_t lib_tolower(const uint32_t *arguments)
{
    return arguments[0] < 256 ? (uint8_t)lower((char)arguments[0]) : arguments[0];
}

uint32_t lib_toupper(const uint32_t *arguments)
{
    const uint32_t c = arguments[0];

    return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
}

uint32_t lib_atoi(const uint32_t *arguments)
{
    const char *text = library_text(arguments[0]);
    uint32_t number = 0;

    while (*text == ' ' || *text == '\t' || *text == '\n') {
        text++;
    }
    const bool is_negative = *text == '-';
    if (*text == '-' || *text == '+') {
        text++;
    }
    for (; *text >= '0' && *text <= '9'; text++) {
        number = (number * 10) + (uint32_t)(*text - '0');
    }
    return is_negative ? 0u - number : number;
}

uint32_t lib_abs(const uint32_t *arguments)
{
    return (int32_t)arguments[0] < 0 ? 0u - arguments[0] : arguments[0];
}

/* ---- Random numbers. The formula is the usual one of Unix ---- */

static uint32_t seed = 1;

uint32_t lib_srand(const uint32_t *arguments)
{
    seed = arguments[0];
    return 0;
}

uint32_t lib_rand(const uint32_t *arguments)
{
    (void)arguments;
    seed = (seed * 1103515245u) + 12345;
    return seed >> 16 & 0x7FFF;
}
