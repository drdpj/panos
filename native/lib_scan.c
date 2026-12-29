/* The C library: scanf and the others like it. */
#include "library.h"
#include "real.h"

/* Where the characters come from: a file, or memory. */
struct input {
    struct library_file *file;
    const char *text;
    uint32_t count;
};

enum {
    LONGEST_FIELD = 128,
};

static int32_t get(struct input *input)
{
    if (input->file) {
        const int32_t c = library_get(input->file);

        input->count += c != NO_CHARACTER ? 1 : 0;
        return c;
    }
    const char c = input->text[input->count];
    if (!c) {
        return NO_CHARACTER;
    }
    input->count++;
    return (uint8_t)c;
}

static void give_back(struct input *input, int32_t c)
{
    if (c == NO_CHARACTER) {
        return;
    }
    if (input->file) {
        library_unget(input->file, c);
    }
    input->count--;
}

static bool is_space(int32_t c)
{
    return c == ' ' || (c >= '\t' && c <= '\r');
}

static void skip_spaces(struct input *input)
{
    int32_t c = get(input);

    while (is_space(c)) {
        c = get(input);
    }
    give_back(input, c);
}

/* ---- Numbers ---- */

/* The value of a digit, or a large number if it isn't one. */
static uint32_t digit_of(int32_t c)
{
    if (c >= '0' && c <= '9') {
        return (uint32_t)(c - '0');
    }
    const int32_t small = c | 0x20;
    return small >= 'a' && small <= 'f' ? (uint32_t)(small - 'a' + 10) : UINT32_MAX;
}

static bool read_word(struct input *input, uint32_t base, uint32_t width, uint32_t *number)
{
    uint32_t value = 0;
    uint32_t digits = 0;
    int32_t c = get(input);
    const bool is_negative = c == '-';

    if (c == '-' || c == '+') {
        c = get(input);
    }
    while (digit_of(c) < base && digits < width) {
        value = (value * base) + digit_of(c);
        digits++;
        c = get(input);
    }
    give_back(input, c);
    *number = is_negative ? 0u - value : value;
    return digits != 0;
}

/* Reads a real number: digits, perhaps a dot and more, and perhaps an exponent. */
static bool read_real(struct input *input, uint64_t *bits)
{
    uint8_t digits[LONGEST_FIELD];
    uint32_t count = 0;
    uint32_t exponent = 0;
    bool any = false;
    int32_t c = get(input);
    const bool is_negative = c == '-';

    if (c == '-' || c == '+') {
        c = get(input);
    }
    while (((c >= '0' && c <= '9') || c == '.') && count < sizeof digits) {
        digits[count] = (uint8_t)c;
        any |= c != '.';
        count++;
        c = get(input);
    }
    if (any && (c == 'e' || c == 'E')) {
        (void)read_word(input, 10, LONGEST_FIELD, &exponent);
    } else {
        give_back(input, c);
    }
    *bits =
        real_from_digits(digits, count, (int32_t)exponent) | (is_negative ? (uint64_t)1 << 63 : 0);
    return any;
}

double lib_atof(const uint32_t *arguments)
{
    struct input input = {.text = library_text(arguments[0])};
    uint64_t bits = 0;
    double number;

    skip_spaces(&input);
    (void)read_real(&input, &bits);
    bytes_copy((uint8_t *)&number, (const uint8_t *)&bits, sizeof number);
    return number;
}

/* ---- Fields ---- */

static bool read_text(struct input *input, uint32_t width, bool stops_at_space, char *to)
{
    uint32_t length = 0;
    int32_t c = 0;

    while (length < width) {
        c = get(input);
        if (c == NO_CHARACTER || (stops_at_space && is_space(c))) {
            give_back(input, c);
            break;
        }
        if (to) {
            to[length] = (char)c;
        }
        length++;
    }
    if (to && stops_at_space) {
        to[length] = 0;
    }
    return length != 0;
}

/* A field that the format asks for. */
struct asked {
    bool is_skipped; /* what is read isn't kept */
    uint32_t width;
    char size;
    char letter;
};

/* A field with a number in it. */
static bool read_number(struct input *input, const struct asked *field, uint8_t *to)
{
    const char letter = field->letter;
    const char size = field->size;
    uint32_t number = 0;
    uint64_t bits = 0;

    if (letter == 'f' || letter == 'e' || letter == 'g') {
        if (!read_real(input, &bits)) {
            return false;
        }
        if (to && size == 'l') {
            bytes_put(to, 4, (uint32_t)bits);
            bytes_put(to + 4, 4, (uint32_t)(bits >> 32));
        } else if (to) {
            bytes_put(to, 4, real_to_float(bits));
        }
        return true;
    }
    uint32_t base = 10;
    if (letter == 'x') {
        base = 16;
    } else if (letter == 'o') {
        base = 8;
    }
    if (!read_word(input, base, field->width, &number)) {
        return false;
    }
    if (to) {
        bytes_put(to, size == 'h' ? 2 : 4, number);
    }
    return true;
}

static bool read_field(struct input *input, const struct asked *field, uint8_t *to)
{
    if (field->letter == 'c') {
        const uint32_t width = field->width == UINT32_MAX ? 1 : field->width;

        return read_text(input, width, false, (char *)to);
    }
    skip_spaces(input);
    if (field->letter == 's') {
        return read_text(input, field->width, true, (char *)to);
    }
    return read_number(input, field, to);
}

/* Something in the format that isn't a field must be the same in the input. */
static bool match(struct input *input, char c)
{
    if (is_space(c)) {
        skip_spaces(input);
        return true;
    }
    const int32_t found = get(input);
    if (found != (uint8_t)c) {
        give_back(input, found);
        return false;
    }
    return true;
}

/* Reads what comes after a %. Returns where the letter is. */
static const char *read_format(const char *format, struct asked *field)
{
    *field = (struct asked){0};
    if (*format == '*') {
        field->is_skipped = true;
        format++;
    }
    for (; *format >= '0' && *format <= '9'; format++) {
        field->width = (field->width * 10) + (uint32_t)(*format - '0');
    }
    if (field->width == 0) {
        field->width = UINT32_MAX;
    }
    if (*format == 'l' || *format == 'h') {
        field->size = *format;
        format++;
    }
    field->letter = *format;
    return format;
}

/* Returns how many fields were read, or NO_CHARACTER if there was nothing to read. */
static uint32_t scan(struct input *input, const char *format, const uint32_t *places)
{
    uint32_t fields = 0;

    for (; *format; format++) {
        struct asked field;

        if (*format != '%' || format[1] == '%') {
            format += *format == '%' ? 1 : 0;
            if (!match(input, *format)) {
                break;
            }
            continue;
        }
        format = read_format(format + 1, &field);
        if (!field.letter ||
            !read_field(input, &field, field.is_skipped ? 0 : AT(places[fields]))) {
            break;
        }
        fields += field.is_skipped ? 0 : 1;
    }
    return fields == 0 && input->count == 0 ? (uint32_t)NO_CHARACTER : fields;
}

uint32_t lib_scanf(const uint32_t *arguments)
{
    struct input input = {.file = &library_data->files[0]};

    return scan(&input, library_text(arguments[0]), arguments + 1);
}

uint32_t lib_fscanf(const uint32_t *arguments)
{
    struct input input = {.file = library_file(arguments[0])};

    return scan(&input, library_text(arguments[1]), arguments + 2);
}

uint32_t lib_sscanf(const uint32_t *arguments)
{
    struct input input = {.text = library_text(arguments[0])};

    return scan(&input, library_text(arguments[1]), arguments + 2);
}

/* The same for scanf: a file, a format, and the address of the places. */
uint32_t lib_doscan(const uint32_t *arguments)
{
    struct input input = {.file = library_file(arguments[0])};

    return input.file ? scan(&input, library_text(arguments[1]), AT(arguments[2])) : 0;
}
