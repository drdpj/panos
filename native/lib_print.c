/* The C library: printf and the others like it. */
#include "library.h"
#include "real.h"

/* The digits of %x are capitals, as in Acorn's library. */

/* What is between the % and the letter. */
struct layout {
    uint32_t width;
    int32_t precision; /* or -1 */
    bool to_the_left;
    char filler;
};

enum {
    LONGEST_NUMBER = 400,
};

void output_put(struct output *output, char c)
{
    if (output->file) {
        library_put(output->file, (uint8_t)c);
    } else {
        output->text[output->count] = c;
    }
    output->count++;
}

/* Writes a text, with the filler on one side. Zeros go after a sign. */
static void put_filled(struct output *output, const char *text, uint32_t length,
                       const struct layout *layout)
{
    const uint32_t filling = layout->width > length ? layout->width - length : 0;
    uint32_t i = 0;

    if (layout->filler == '0' && length != 0 && text[0] == '-') {
        output_put(output, '-');
        i = 1;
    }
    for (uint32_t j = 0; j < filling && !layout->to_the_left; j++) {
        output_put(output, layout->filler);
    }
    for (; i < length; i++) {
        output_put(output, text[i]);
    }
    for (uint32_t j = 0; j < filling && layout->to_the_left; j++) {
        output_put(output, ' ');
    }
}

static void put_number(struct output *output, uint32_t number, uint32_t base, bool is_negative,
                       const struct layout *layout)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[33];
    uint32_t at = sizeof text;

    do {
        at--;
        text[at] = digits[number % base];
        number /= base;
    } while (number != 0);
    if (is_negative) {
        at--;
        text[at] = '-';
    }
    put_filled(output, text + at, (uint32_t)sizeof text - at, layout);
}

static void put_text(struct output *output, const char *text, struct layout *layout)
{
    uint32_t length = 0;

    while ((layout->precision < 0 || length < (uint32_t)layout->precision) && text[length]) {
        length++;
    }
    layout->filler = ' ';
    put_filled(output, text, length, layout);
}

/* Writes one value. Returns how many words it had, or 0 for a letter that isn't known. */
static uint32_t put_value(struct output *output, char letter, const uint32_t *value,
                          struct layout *layout)
{
    static char number[LONGEST_NUMBER];
    const char c = (char)value[0];

    switch (letter) {
    case 'd':
        put_number(output, (int32_t)value[0] < 0 ? 0u - value[0] : value[0], 10,
                   (int32_t)value[0] < 0, layout);
        return 1;
    case 'u':
        put_number(output, value[0], 10, false, layout);
        return 1;
    case 'o':
        put_number(output, value[0], 8, false, layout);
        return 1;
    case 'x':
        put_number(output, value[0], 16, false, layout);
        return 1;
    case 'c':
        layout->filler = ' ';
        put_filled(output, &c, 1, layout);
        return 1;
    case 's':
        put_text(output, value[0] != 0 ? library_text(value[0]) : "(null)", layout);
        return 1;
    case 'e':
    case 'f':
    case 'g':
        put_filled(
            output, number,
            output_real((uint64_t)value[1] << 32 | value[0], letter, layout->precision, number),
            layout);
        return 2;
    default:
        return 0;
    }
}

/* Reads a number, or takes the next value for a star. */
static uint32_t read_number(const char **format, const uint32_t **values)
{
    uint32_t number = 0;

    if (**format == '*') {
        number = **values;
        (*values)++;
        (*format)++;
        return number;
    }
    for (; **format >= '0' && **format <= '9'; (*format)++) {
        number = (number * 10) + (uint32_t)(**format - '0');
    }
    return number;
}

static struct layout read_layout(const char **format, const uint32_t **values)
{
    struct layout layout = {.precision = -1, .filler = ' '};

    if (**format == '-') {
        layout.to_the_left = true;
        (*format)++;
    }
    if (**format == '0') {
        layout.filler = layout.to_the_left ? ' ' : '0';
        (*format)++;
    }
    layout.width = read_number(format, values);
    if (**format == '.') {
        (*format)++;
        layout.precision = (int32_t)read_number(format, values);
    }
    if (**format == 'l' || **format == 'h') {
        (*format)++; /* every whole number is a word */
    }
    return layout;
}

void output_format(struct output *output, const char *format, const uint32_t *values)
{
    while (*format) {
        if (*format != '%') {
            output_put(output, *format);
            format++;
            continue;
        }
        format++;
        struct layout layout = read_layout(&format, &values);
        const uint32_t used = put_value(output, *format, values, &layout);

        values += used;
        if (used == 0 && *format) {
            output_put(output, *format); /* %% too */
        }
        format += *format ? 1 : 0;
    }
}

uint32_t lib_printf(const uint32_t *arguments)
{
    struct output output = {.file = &library_data->files[1]};

    output_format(&output, library_text(arguments[0]), arguments + 1);
    return output.count;
}

uint32_t lib_fprintf(const uint32_t *arguments)
{
    struct output output = {.file = library_file(arguments[0])};

    output_format(&output, library_text(arguments[1]), arguments + 2);
    return output.count;
}

uint32_t lib_sprintf(const uint32_t *arguments)
{
    struct output output = {.text = library_text(arguments[0])};

    output_format(&output, library_text(arguments[1]), arguments + 2);
    output.text[output.count] = 0;
    return output.count;
}

/* What printf and the others are made of in Acorn's library: a format, the address of the values,
   and a file. */
uint32_t lib_doprnt(const uint32_t *arguments)
{
    struct output output = {.file = library_file(arguments[2])};

    if (!output.file) {
        return 0;
    }
    output_format(&output, library_text(arguments[0]), AT(arguments[1]));
    return output.count;
}
