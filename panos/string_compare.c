/* Comparing strings and arrays of characters. From Panos 1.40, module 9 (019D1 to 01BAD).
   string.c explains the letters C and S, and "high". */
#include "panos.h"

/* The highest index of an S, whose text always ends at a zero byte. */
static const uint32_t NO_LIMIT = 0xFFFFFFFFu;

/* Acorn: 00BA0, in module 6 */
static uint8_t capital(uint8_t c)
{
    return c >= 'a' && c <= 'z' ? (uint8_t)(c - 'a' + 'A') : c;
}

/* The character at an index, or zero if that is past the end of the array. */
static uint8_t character(const char *s, uint32_t high, uint32_t index)
{
    return index <= high ? (uint8_t)s[index] : 0;
}

/* Compares two texts by their character codes. If "exact" is false, small letters count as
   capitals. Acorn: 01AC0 */
static comparison_t compare(const char *a, uint32_t a_high, const char *b, uint32_t b_high,
                            bool exact)
{
    for (uint32_t i = 0;; i++) {
        uint8_t a_character = character(a, a_high, i);
        uint8_t b_character = character(b, b_high, i);

        if (!exact) {
            a_character = capital(a_character);
            b_character = capital(b_character);
        }
        if (a_character != b_character) {
            return a_character < b_character ? STRING_LESS : STRING_GREATER;
        }
        if (a_character == 0) {
            return STRING_EQUAL;
        }
    }
}

/* Acorn: 01B54 */
comparison_t String_CompareCC(const char *a, uint32_t a_count, const char *b, uint32_t b_count,
                              bool exact)
{
    return compare(a, a_count - 1, b, b_count - 1, exact);
}

/* Acorn: 01B72 */
comparison_t String_CompareSS(const char *a, const char *b, bool exact)
{
    return compare(a, NO_LIMIT, b, NO_LIMIT, exact);
}

/* Nothing in Panos 1.4 calls this one. Acorn: 01B90 */
comparison_t String_CompareCS(const char *a, uint32_t a_count, const char *b, bool exact)
{
    return compare(a, a_count - 1, b, NO_LIMIT, exact);
}

/* ---- Is it the same? ---- */

/* Acorn: 019D1 */
bool String_EqualCC(const char *a, uint32_t a_count, const char *b, uint32_t b_count)
{
    return String_CompareCC(a, a_count, b, b_count, true) == STRING_EQUAL;
}

/* Nothing in Panos 1.4 calls this one. Acorn: 01A46 */
bool String_EqualSS(const char *a, const char *b)
{
    return String_CompareSS(a, b, true) == STRING_EQUAL;
}

/* Nothing in Panos 1.4 calls this one. Acorn: 01A72 */
bool String_EqualCS(const char *a, uint32_t a_count, const char *b)
{
    return String_CompareCS(a, a_count, b, true) == STRING_EQUAL;
}

/* The name is ours. Acorn: 0AFAD, in module 26 */
bool String_EqualNoCaseCC(const char *a, uint32_t a_count, const char *b, uint32_t b_count)
{
    return String_CompareCC(a, a_count, b, b_count, false) == STRING_EQUAL;
}
