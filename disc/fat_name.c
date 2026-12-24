/* FAT: long and short names.

   Every file has a short name: 8 characters and 3 more, in capitals. If that isn't its real name,
   the slots before it have the long one, the last part first. Each has a check byte made from the
   short name, as an old program may change that and not know about the long one. */
#include "fat_private.h"

enum {
    BASE_SIZE = 8,
    EXTENSION_SIZE = 3,
    PART_LENGTH = 13, /* characters of a long name in each slot */
    LONG_CHECK = 13,
    LAST_PART = 0x40,
    PART_NUMBER = 0x1F,
    SMALL_BASE = 0x08, /* the short name is really in small letters */
    SMALL_EXTENSION = 0x10,
    ESCAPED_E5 = 0x05, /* E5 at the start would mean that the file has been deleted */
};

/* Where the characters of a long name are in its slot. Each has two bytes. */
static const uint8_t character_at[PART_LENGTH] = {1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};

/* ---- Short names ---- */

uint8_t fat_short_check(const uint8_t *short_name)
{
    uint32_t sum = 0;

    for (int i = 0; i < SHORT_NAME_SIZE; i++) {
        sum = ((sum & 1) << 7) + (sum >> 1) + short_name[i];
        sum &= 0xFF;
    }
    return (uint8_t)sum;
}

/* Copies a part of a short name, without the spaces after it. Returns the end of what it wrote. */
static char *copy_part(const uint8_t *from, int size, bool small, char *to)
{
    while (size > 0 && from[size - 1] == ' ') {
        size--;
    }
    for (int i = 0; i < size; i++) {
        char c = (char)from[i];

        *to = small && c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
        to++;
    }
    return to;
}

/* Makes a file's name from its short name. */
void fat_short_to_name(const uint8_t *slot, char *name)
{
    uint8_t small = slot[SLOT_SMALL_LETTERS];
    char *end = copy_part(slot, BASE_SIZE, (small & SMALL_BASE) != 0, name);

    if (slot[BASE_SIZE] != ' ') {
        *end = '.';
        end = copy_part(slot + BASE_SIZE, EXTENSION_SIZE, (small & SMALL_EXTENSION) != 0, end + 1);
    }
    *end = 0;
    if (slot[0] == ESCAPED_E5) {
        name[0] = (char)0xE5;
    }
}

/* Can a character be in a short name? */
static bool is_short_character(char c)
{
    const char *others = "!#$%&'()-@^_`{}~";

    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
        return true;
    }
    while (*others && *others != c) {
        others++;
    }
    return *others != 0;
}

static void clear_short(uint8_t *short_name)
{
    for (int i = 0; i < SHORT_NAME_SIZE; i++) {
        short_name[i] = ' ';
    }
}

/* If a name is good as a short name, just as it is, makes that and returns true. */
bool fat_name_to_short(const char *name, uint8_t *short_name)
{
    int at = 0;
    int limit = BASE_SIZE;

    clear_short(short_name);
    for (; *name; name++) {
        if (*name == '.' && limit == BASE_SIZE && at != 0 && name[1] != 0) {
            at = BASE_SIZE;
            limit = SHORT_NAME_SIZE;
        } else if (at < limit && is_short_character(*name)) {
            short_name[at] = (uint8_t)*name;
            at++;
        } else {
            return false;
        }
    }
    return at != 0;
}

/* Copies the characters of a name that a short name can have, up to "end" or until it is full. */
static int copy_short(const char *from, const char *end, uint8_t *to, int size)
{
    int length = 0;

    for (; from != end && length < size; from++) {
        if (*from != ' ' && *from != '.') {
            char c = bytes_capital(*from);

            to[length] = (uint8_t)(is_short_character(c) ? c : '_');
            length++;
        }
    }
    return length;
}

/* Makes a short name for a file with a long one, such as LONGNA~1.TXT. */
void fat_make_short(const char *name, uint32_t number, uint8_t *short_name)
{
    const char *dot = 0;
    const char *end = name;
    uint8_t digits[BASE_SIZE];
    int digit_count = 0;

    for (; *end; end++) {
        if (*end == '.' && end != name) {
            dot = end;
        }
    }
    for (; number != 0; number /= 10) {
        digits[digit_count] = (uint8_t)('0' + (number % 10));
        digit_count++;
    }
    clear_short(short_name);
    int length = copy_short(name, dot ? dot : end, short_name, BASE_SIZE - 1 - digit_count);
    short_name[length] = '~';
    for (int i = 1; i <= digit_count; i++) {
        short_name[length + i] = digits[digit_count - i];
    }
    if (dot) {
        (void)copy_short(dot, end, short_name + BASE_SIZE, EXTENSION_SIZE);
    }
}

/* ---- Long names ---- */

uint32_t fat_long_parts(uint32_t length)
{
    return (length + PART_LENGTH - 1) / PART_LENGTH;
}

/* Puts a part of a long name in its place in the name. The last part, which comes first, has the
   end of the name too. Returns false if the name would be too long. */
bool fat_long_get(const uint8_t *slot, char *name)
{
    uint32_t start = ((slot[0] & PART_NUMBER) - 1u) * PART_LENGTH;

    if (start > LONGEST_FILE_NAME) {
        return false;
    }
    if ((slot[0] & LAST_PART) != 0 && start + PART_LENGTH <= LONGEST_FILE_NAME) {
        name[start + PART_LENGTH] = 0;
    }
    for (uint32_t i = 0; i < PART_LENGTH; i++) {
        uint32_t c = bytes_get(slot + character_at[i], 2);

        if (start + i > LONGEST_FILE_NAME) {
            return c == 0xFFFF; /* only what is after the end may be here */
        }
        name[start + i] = c <= 0xFF ? (char)c : '_';
        if (c == 0) {
            break;
        }
    }
    return true;
}

/* Makes a slot for a part of a long name. "part" starts at 1. */
void fat_long_put(uint8_t *slot, const char *name, uint32_t length, uint32_t part, uint8_t check)
{
    uint32_t start = (part - 1) * PART_LENGTH;

    bytes_clear(slot, SLOT_SIZE);
    slot[0] = (uint8_t)(part | (part == fat_long_parts(length) ? LAST_PART : 0u));
    slot[SLOT_ATTRIBUTES] = FAT_LONG_NAME;
    slot[LONG_CHECK] = check;
    for (uint32_t i = 0; i < PART_LENGTH; i++) {
        uint32_t c = 0xFFFF; /* what is after the end */

        if (start + i < length) {
            c = (uint8_t)name[start + i];
        } else if (start + i == length) {
            c = 0;
        }
        bytes_put(slot + character_at[i], 2, c);
    }
}

/* The capital of a letter, also of those with accents in Latin-1. */
static uint8_t any_capital(char letter)
{
    uint8_t c = (uint8_t)bytes_capital(letter);

    return c >= 0xE0 && c <= 0xFE && c != 0xF7 ? (uint8_t)(c - 0x20) : c;
}

/* Are these the same, apart from capitals? */
bool fat_names_same(const char *a, const char *b)
{
    while (*a && any_capital(*a) == any_capital(*b)) {
        a++;
        b++;
    }
    return any_capital(*a) == any_capital(*b);
}
