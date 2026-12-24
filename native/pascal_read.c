/* The library of Pascal programs: reading numbers from a text. */
#include "pascal_library.h"
#include "real.h"

enum {
    MOST_DIGITS = 100,
};

static address_t selected; /* the file that the next procedures read */

uint32_t pascal_select_input(const uint32_t *arguments)
{
    selected = arguments[0];
    return 0;
}

struct pascal_file *pascal_input(void)
{
    return pascal_find_file(selected);
}

/* The next character. The end of the file is like that of a line, but only once. */
char pascal_character(struct pascal_file *file)
{
    pascal_load(file);
    if (file->is_at_end) {
        pascal_fail("GET after EOF");
    }
    return *(const char *)AT(file->buffer);
}

uint32_t pascal_read_character(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_input();
    const char c = pascal_character(file);

    (void)arguments;
    pascal_next(file);
    return (uint8_t)c;
}

uint32_t pascal_read_line(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_input();

    (void)arguments;
    while ((void)pascal_character(file), !file->is_at_line_end) {
        pascal_next(file);
    }
    pascal_next(file);
    return 0;
}

/* ---- Numbers ---- */

static bool is_digit(char c)
{
    return c >= '0' && c <= '9';
}

/* Goes past spaces and ends of lines, and a sign. Returns whether that is a minus. */
static bool begin_number(struct pascal_file *file)
{
    while (pascal_character(file) == ' ' || pascal_character(file) == '\t') {
        pascal_next(file);
    }
    const char sign = pascal_character(file);
    if (sign == '-' || sign == '+') {
        pascal_next(file);
    }
    if (!is_digit(pascal_character(file))) {
        pascal_fail("illegal number syntax");
    }
    return sign == '-';
}

uint32_t pascal_read_integer(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_input();
    const bool is_negative = begin_number(file);
    uint32_t number = 0;

    (void)arguments;
    while (is_digit(pascal_character(file))) {
        const uint32_t digit = (uint32_t)(pascal_character(file) - '0');

        if (number > ((uint32_t)INT32_MAX - digit) / 10) {
            pascal_fail("Integer overflow");
        }
        number = (number * 10) + digit;
        pascal_next(file);
    }
    return is_negative ? 0u - number : number;
}

/* Adds the digits that come next to some others. There is always room for one more. */
static uint32_t add_digits(struct pascal_file *file, uint8_t *digits, uint32_t count)
{
    while (is_digit(pascal_character(file))) {
        if (count == MOST_DIGITS) {
            pascal_fail("A number has too many digits");
        }
        digits[count] = (uint8_t)pascal_character(file);
        count++;
        pascal_next(file);
    }
    return count;
}

/* What comes after the "e", if there is one. */
static int32_t read_exponent(struct pascal_file *file)
{
    enum {
        MOST = 9999, /* so large that the number is 0 or too large anyway */
    };

    const char letter = pascal_character(file);
    int32_t exponent = 0;

    if (letter != 'e' && letter != 'E') {
        return 0;
    }
    pascal_next(file);
    const bool is_negative = begin_number(file);
    while (is_digit(pascal_character(file))) {
        exponent = exponent < MOST ? (exponent * 10) + (pascal_character(file) - '0') : MOST;
        pascal_next(file);
    }
    return is_negative ? -exponent : exponent;
}

double pascal_read_real(const uint32_t *arguments)
{
    struct pascal_file *const file = pascal_input();
    uint8_t digits[MOST_DIGITS + 1];
    const bool is_negative = begin_number(file);
    uint32_t count = add_digits(file, digits, 0);

    (void)arguments;
    if (pascal_character(file) == '.') {
        digits[count] = '.';
        pascal_next(file);
        if (!is_digit(pascal_character(file))) {
            pascal_fail("illegal number syntax");
        }
        count = add_digits(file, digits, count + 1);
    }
    const int32_t exponent = read_exponent(file);
    const uint64_t bits = real_from_digits(digits, count, exponent);
    const double number = library_real((const uint32_t *)(const void *)&bits);
    return is_negative ? -number : number;
}
