/* Reading I-code. */
#include "icode.h"

static const uint8_t *next;
static const uint8_t *end;
static uint32_t line;

void icode_start(const uint8_t *code, uint32_t size)
{
    next = code;
    end = code + size;
    line = 0;
}

bool icode_has_more(void)
{
    return next < end;
}

uint32_t icode_line(void)
{
    return line;
}

void icode_set_line(uint32_t new_line)
{
    line = new_line;
}

uint32_t icode_byte(void)
{
    if (next >= end) {
        native_fail("the I-code ends too early");
        return 0;
    }
    const uint8_t byte = *next;
    next++;
    return byte;
}

enum icode icode_next(void)
{
    /* If it isn't one of them, build.c says so.
       NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) */
    return (enum icode)icode_byte();
}

uint32_t icode_short(void)
{
    const uint32_t high = icode_byte();

    return high << 8 | icode_byte();
}

int32_t icode_word(void)
{
    const uint32_t high = icode_short();

    return (int32_t)(high << 16 | icode_short());
}

struct icode_text icode_digits(uint32_t length)
{
    const struct icode_text text = {next, length};

    if (length > (uint32_t)(end - next)) {
        native_fail("the I-code ends too early");
        return (struct icode_text){0};
    }
    next += length;
    return text;
}

struct icode_text icode_text(void)
{
    return icode_digits(icode_byte());
}

struct icode_text icode_name(void)
{
    struct icode_text text = {next, 0};

    while (icode_has_more() && *next != ',') {
        next++;
        text.length++;
    }
    (void)icode_byte();
    return text;
}
