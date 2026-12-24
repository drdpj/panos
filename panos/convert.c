/* Convert: numbers and Booleans to and from strings. From Panos 1.40, module 36 (10684 to 10B07).
   A number can begin with its base, as in 16_FF. Without one it is in base 10. */
#include "panos.h"

/* The error codes. 0.12 had another one, for a digit too big for its base. */
enum {
    BAD_BASE = 0,
    BAD_NUMBER_STRING = 1,
    BAD_BASE_IN_STRING = 2,
    TOO_BIG = 3,
    BAD_BOOLEAN = 4,
};

enum {
    LOWEST_BASE = 2,
    HIGHEST_BASE = 36,
};

/* The text of the number that is being converted. The longest has a sign, a base and 32 digits. */
static char buffer[36];
static uint32_t buffer_length;

/* Acorn: 10684 */
static result_t convert_error(uint32_t code)
{
    return PANOS_ERROR(FACILITY_CONVERT, code);
}

static bool is_base(uint32_t base)
{
    return base >= LOWEST_BASE && base <= HIGHEST_BASE;
}

/* ---- From strings ---- */

/* The value of a digit in the highest base, or HIGHEST_BASE if the character isn't one. */
static uint32_t digit_value(uint8_t c)
{
    if (c >= '0' && c <= '9') {
        return c - (uint32_t)'0';
    }
    if (c >= 'A' && c <= 'Z') {
        return c - (uint32_t)'A' + 10;
    }
    if (c >= 'a' && c <= 'z') {
        return c - (uint32_t)'a' + 10;
    }
    return HIGHEST_BASE;
}

/* Adds a digit to the end of a number. */
static result_t add_digit(uint32_t *number, uint32_t digit, uint32_t base)
{
    if (digit >= base) {
        return convert_error(BAD_NUMBER_STRING);
    }
    if ((UINT32_MAX - digit) / base < *number) {
        return convert_error(TOO_BIG);
    }
    *number = (*number * base) + digit;
    return 0;
}

/* Reads a number without a sign, starting at an index.
   FAULT: only one base should be allowed. The original has a check for a second one, but it never
   works. So 10_16_FF is accepted, as 255. Acorn: 106FF */
static result_t read_number(const char *s, uint32_t count, uint32_t index, uint32_t *number)
{
    uint32_t length = String_LengthC(s, count);
    uint32_t base = 10;
    bool digit_seen = false; /* since the start, or since the base */

    *number = 0;
    for (; index < length; index++) {
        if (s[index] == '_' && digit_seen) {
            /* What came before was the base. */
            base = *number;
            *number = 0;
            digit_seen = false;
            if (!is_base(base)) {
                return convert_error(BAD_BASE_IN_STRING);
            }
        } else {
            result_t result = add_digit(number, digit_value((uint8_t)s[index]), base);

            if (result < 0) {
                return result;
            }
            digit_seen = true;
        }
    }
    return digit_seen ? 0 : convert_error(BAD_NUMBER_STRING);
}

/* Acorn: 10819 */
result_t Convert_StringToInteger(int32_t *number, const char *s, uint32_t count)
{
    bool negative = s[0] == '-';
    bool has_sign = negative || s[0] == '+';
    uint32_t largest = negative ? 0x80000000u : 0x7FFFFFFFu;
    uint32_t value;
    result_t result = read_number(s, count, has_sign ? 1 : 0, &value);

    if (result < 0) {
        return result;
    }
    if (value > largest) {
        return convert_error(TOO_BIG);
    }
    *number = (int32_t)(negative ? 0u - value : value);
    return 0;
}

/* Acorn: 10884 */
result_t Convert_StringToCardinal(uint32_t *number, const char *s, uint32_t count)
{
    if (s[0] == '-') {
        return convert_error(BAD_NUMBER_STRING);
    }
    return read_number(s, count, s[0] == '+' ? 1 : 0, number);
}

/* Small letters count as capitals. Acorn: 109E6 */
result_t Convert_StringToBoolean(uint32_t *value, const char *s, uint32_t count)
{
    if (String_EqualNoCaseCC("True", 4, s, count)) {
        *value = 1;
    } else if (String_EqualNoCaseCC("False", 5, s, count)) {
        *value = 0;
    } else {
        return convert_error(BAD_BOOLEAN);
    }
    return 0;
}

/* ---- To strings ---- */

static void put(char c)
{
    buffer[buffer_length] = c;
    buffer_length++;
}

/* Puts a number in the buffer. Digits above 9 are capitals. 0.12 used small letters.
   Acorn: 106C9, 10698 */
static void put_digits(uint32_t number, uint32_t base)
{
    static const char digits[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    uint32_t place = 1;

    while (number / place >= base) {
        place *= base;
    }
    for (; place != 0; place /= base) {
        put(digits[number / place % base]);
    }
}

/* Puts a number in the buffer after its base, unless that is 10. Then ends the string. */
static void put_number(uint32_t number, uint32_t base)
{
    if (base != 10) {
        put_digits(base, 10);
        put('_');
    }
    put_digits(number, base);
    buffer[buffer_length] = 0;
}

/* If the array is too short, this stops the program. CardinalToString returns an error instead.
   Acorn: 108BC */
result_t Convert_IntegerToString(char *s, uint32_t count, uint32_t *length, int32_t number,
                                 uint32_t base)
{
    uint32_t magnitude = (uint32_t)number;

    buffer_length = 0;
    if (!is_base(base)) {
        return convert_error(BAD_BASE);
    }
    if (number < 0) {
        magnitude = 0u - magnitude;
        put('-');
    }
    put_number(magnitude, base);
    String_CopyCC(buffer, sizeof buffer, s, count);
    *length = buffer_length;
    return 0;
}

/* Acorn: 10937 */
result_t Convert_CardinalToString(char *s, uint32_t count, uint32_t *length, uint32_t number,
                                  uint32_t base)
{
    buffer_length = 0;
    if (!is_base(base)) {
        return convert_error(BAD_BASE);
    }
    put_number(number, base);
    if (buffer_length > count) {
        return PANOS_BUFFER_ERROR(FACILITY_CONVERT);
    }
    String_CopyCC(buffer, sizeof buffer, s, count);
    *length = buffer_length;
    return 0;
}

/* Acorn: 109AE */
result_t Convert_BooleanToString(char *s, uint32_t count, uint32_t *length, uint32_t value)
{
    if (value) {
        String_CopyCC("True", 4, s, count);
    } else {
        String_CopyCC("False", 5, s, count);
    }
    *length = String_LengthC(s, count);
    return 0;
}

/* ---- The X versions ----
   They signal an error to the program and do not return it. Those that make a string return its
   length. */

/* Signals a result if it is an error. "arguments" is how many words of arguments the program
   gave. */
static void signal_error(result_t result, uint32_t arguments)
{
    if (result < 0) {
        Handler_SystemSignal(result, arguments);
    }
}

/* Acorn: 10A48 */
int32_t Convert_XStringToInteger(const char *s, uint32_t count)
{
    int32_t value = 0;

    signal_error(Convert_StringToInteger(&value, s, count), 2);
    return value;
}

/* Acorn: 10A69 */
uint32_t Convert_XStringToCardinal(const char *s, uint32_t count)
{
    uint32_t value = 0;

    signal_error(Convert_StringToCardinal(&value, s, count), 2);
    return value;
}

/* Acorn: 10A27 */
uint32_t Convert_XStringToBoolean(const char *s, uint32_t count)
{
    uint32_t value = 0;

    signal_error(Convert_StringToBoolean(&value, s, count), 2);
    return value;
}

/* Acorn: 10A8A */
uint32_t Convert_XIntegerToString(char *s, uint32_t count, int32_t number, uint32_t base)
{
    uint32_t length = 0;

    signal_error(Convert_IntegerToString(s, count, &length, number, base), 4);
    return length;
}

/* Acorn: 10AB1 */
uint32_t Convert_XCardinalToString(char *s, uint32_t count, uint32_t number, uint32_t base)
{
    uint32_t length = 0;

    signal_error(Convert_CardinalToString(s, count, &length, number, base), 4);
    return length;
}

/* Acorn: 10AD8 */
uint32_t Convert_XBooleanToString(char *s, uint32_t count, uint32_t value)
{
    uint32_t length = 0;

    signal_error(Convert_BooleanToString(s, count, &length, value), 3);
    return length;
}
