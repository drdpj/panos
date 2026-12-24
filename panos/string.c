/* String: strings and arrays of characters. From Panos 1.40, module 9 (0174C to 01CAF).

   The names are those of 0.12. Their last letters say what the arguments are:
     C  an array and the count of its elements. The text ends at a zero byte, or with the array.
     S  a string made by String_New, which always ends with a zero byte.

   Inside, an array is described by its highest index, "count - 1", as in Modula-2. For an empty
   array that wraps round to the highest number there is, as it does in the original.

   DIFFERENT: if the heap is full, the original goes on to write over the start of memory. Here
   the procedures that make a string return a null pointer, and String_ConcatCC does without the
   heap.

   The procedures that compare are in string_compare.c. */
#include "machine.h"

/* The highest index of an S, whose text always ends at a zero byte. */
static const uint32_t NO_LIMIT = 0xFFFFFFFFu;

/* ---- Making and disposing of strings ---- */

/* Makes a string with room for "length" characters. They are all zero. Acorn: 0174C */
char *String_New(uint32_t length)
{
    address_t address;

    Storage_Allocate(&address, length + 1);
    if (address == NIL) {
        return 0;
    }
    char *s = AT(address);
    for (uint32_t i = 0; i <= length; i++) {
        s[i] = 0;
    }
    return s;
}

/* Gives back a string's store, and sets the variable to null. A null string is allowed.
   Acorn: 017A6 */
void String_Dispose(char **s)
{
    if (*s) {
        Store_SystemDeallocate(ADDRESS_OF(*s));
    }
    *s = 0;
}

/* ---- Lengths ---- */

/* The number of characters before the zero byte, or before the end of the array. Acorn: 0176E */
uint32_t String_LengthC(const char *s, uint32_t count)
{
    uint32_t high = count - 1;
    uint32_t i = 0;

    while (i <= high && s[i] != 0) {
        i++;
    }
    return i;
}

/* Acorn: 0178E */
uint32_t String_LengthS(const char *s)
{
    return String_LengthC(s, NO_LIMIT);
}

/* ---- Copying ---- */

/* Copies text, and ends it with a zero byte if there is room for one. If the text itself does not
   fit, the program is stopped. Acorn: 017B5 */
static void copy(const char *from, uint32_t from_high, char *to, uint32_t to_high)
{
    uint32_t i = 0;

    while (i <= from_high && from[i] != 0) {
        if (i > to_high) {
            System_RangeError(0);
        } else {
            to[i] = from[i];
        }
        i++;
    }
    if (i <= to_high) {
        to[i] = 0;
    }
}

/* Acorn: 017F1 */
void String_CopyCC(const char *from, uint32_t from_count, char *to, uint32_t to_count)
{
    copy(from, from_count - 1, to, to_count - 1);
}

/* Acorn: 01836 */
void String_CopySC(const char *from, char *to, uint32_t to_count)
{
    copy(from, NO_LIMIT, to, to_count - 1);
}

/* Makes a new string from the first "length" characters. */
static char *copy_to_new(const char *from, uint32_t length)
{
    char *s = String_New(length);
    uint32_t high = length != 0 ? length - 1 : 0;

    if (s) {
        copy(from, high, s, high);
    }
    return s;
}

/* Acorn: 0180C */
char *String_CopyCS(const char *from, uint32_t count)
{
    return copy_to_new(from, String_LengthC(from, count));
}

/* Acorn: 01851 */
char *String_CopySS(const char *from)
{
    return copy_to_new(from, String_LengthS(from));
}

/* ---- Joining ---- */

/* Makes a new string of one text followed by another. Acorn: 01878 */
static char *join(const char *a, uint32_t a_high, const char *b, uint32_t b_high)
{
    uint32_t a_length = String_LengthC(a, a_high + 1);
    uint32_t b_length = String_LengthC(b, b_high + 1);
    char *s = String_New(a_length + b_length);

    if (!s) {
        return 0;
    }
    for (uint32_t i = 0; i < a_length; i++) {
        s[i] = a[i];
    }
    for (uint32_t i = 0; i < b_length; i++) {
        s[a_length + i] = b[i];
    }
    return s;
}

/* Acorn: 018D7 */
char *String_ConcatSS(const char *a, const char *b)
{
    return join(a, NO_LIMIT, b, NO_LIMIT);
}

/* Nothing in Panos 1.4 calls this one. The name is ours. Acorn: 018F2 */
char *String_ConcatCS(const char *a, uint32_t a_count, const char *b)
{
    return join(a, a_count - 1, b, NO_LIMIT);
}

/* The name is ours. Acorn: 0190D */
char *String_ConcatSC(const char *a, const char *b, uint32_t b_count)
{
    return join(a, NO_LIMIT, b, b_count - 1);
}

/* Puts a in front of the text that is in "to" already, without using the heap. */
static void put_before(const char *a, uint32_t a_count, char *to, uint32_t to_count)
{
    uint32_t a_length = String_LengthC(a, a_count);
    uint32_t length = String_LengthC(to, to_count);

    if (a_length + length > to_count) {
        System_RangeError(0);
        return;
    }
    if (a_length + length < to_count) {
        to[a_length + length] = 0;
    }
    for (uint32_t i = length; i > 0; i--) {
        to[a_length + i - 1] = to[i - 1];
    }
    for (uint32_t i = 0; i < a_length; i++) {
        to[i] = a[i];
    }
}

/* Puts one text followed by another in an array, which may be the same as either of them. If they
   don't fit, the program is stopped. The name is ours: 0.12 had AppendCC and PrependCC instead.
   Acorn: 01928 */
void String_ConcatCC(const char *a, uint32_t a_count, const char *b, uint32_t b_count, char *to,
                     uint32_t to_count)
{
    uint32_t to_high = to_count - 1;
    uint32_t b_high = b_count - 1;
    char *b_copy = 0;

    if (b == to) {
        /* Copying a would destroy b, so keep b somewhere else. */
        b_copy = String_CopyCS(b, b_count);
        if (!b_copy) {
            put_before(a, a_count, to, to_count);
            return;
        }
        b = b_copy;
        b_high = NO_LIMIT;
    }
    if (a != to) {
        String_CopyCC(a, a_count, to, to_count);
    }

    uint32_t end = String_LengthC(a, a_count);
    for (uint32_t i = 0; i <= b_high && b[i] != 0; i++) {
        if (end > to_high) {
            System_RangeError(0);
        } else {
            to[end] = b[i];
        }
        end++;
    }
    if (end <= to_high) {
        to[end] = 0;
    }
    String_Dispose(&b_copy);
}

/* ---- Finding and extracting ---- */

/* Looks for a character, starting at *index. If it is there, sets *index to its place and returns
   true. If not, sets *index to the length of the text. Acorn: 01BAE */
bool String_FindC(const char *s, uint32_t count, char wanted, uint32_t *index)
{
    uint32_t length = String_LengthC(s, count);

    for (uint32_t i = *index; i < length; i++) {
        if (s[i] == wanted) {
            *index = i;
            return true;
        }
    }
    *index = length;
    return false;
}

/* Acorn: 01BF0 */
bool String_FindS(const char *s, char wanted, uint32_t *index)
{
    return String_FindC(s, NO_LIMIT, wanted, index);
}

/* Copies the characters at "from" and after it, up to but not including "to".
   FAULT: both checks should stop one place sooner. As it is, one element past the end of either
   array can be used before the program is stopped. The original stops it in another way than
   System_RangeError, at 18F2D. Acorn: 01C26 */
void String_ExtractCC(const char *s, uint32_t count, uint32_t from, uint32_t to, char *result,
                      uint32_t result_count)
{
    uint32_t i = 0;

    while (from < to) {
        if (from > count || i > result_count) {
            System_RangeError(0);
        }
        result[i] = s[from];
        i++;
        from++;
    }
    if (i <= result_count - 1) {
        result[i] = 0;
    }
}

/* Makes a new string from the same characters as String_ExtractCC. Acorn: 01C65 */
char *String_ExtractSS(const char *s, uint32_t from, uint32_t to)
{
    uint32_t length = to > from ? to - from : 0;
    char *result = String_New(length);

    if (!result) {
        return 0;
    }
    for (uint32_t i = 0; i < length; i++) {
        result[i] = s[from + i];
    }
    return result;
}
