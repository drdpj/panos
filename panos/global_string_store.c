/* GlobalString: where the names and values are kept. From Panos 1.40, module 25.

   They are in one piece of store, one after the other. Each is the length of its name in one byte,
   the name, the length of its value in one byte, and the value. Capitals and small letters are the
   same in a name.

   Many names begin in the same way. Seven beginnings are kept as one character, from 128 up. */
#include "global_string_private.h"

enum {
    LONGEST_ITEM = 255,
    FIRST_BEGINNING = 128,
};

/* The beginnings that are kept as one character. The first that fits is used, so "File$dfs:-" has
   to be before "File$". The original makes this table when it starts, from one long string. */
static const char *const beginnings[] = {
    "Context$", "File$dfs:-", "File$", "Program$", "Alias$", "CLI$", "Link$Lib",
};

enum {
    BEGINNINGS = sizeof beginnings / sizeof *beginnings,
};

/* A name as it is kept: perhaps a character for its beginning, and then the rest of it. */
struct name {
    uint8_t beginning; /* 0 if there isn't one */
    const char *rest;
    uint32_t rest_length;
};

static address_t area;
static uint32_t area_size;
static uint32_t area_used;

/* ---- Names ---- */

static uint8_t small_letter(uint8_t c)
{
    return c >= 'A' && c <= 'Z' ? (uint8_t)(c - 'A' + 'a') : c;
}

/* Are these the same, apart from capitals? */
static bool same_text(const char *a, const char *b, uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        if (small_letter((uint8_t)a[i]) != small_letter((uint8_t)b[i])) {
            return false;
        }
    }
    return true;
}

/* Acorn: 0B04A, in module 26 */
bool GlobalString_BeginsWith(const char *name, uint32_t count, const char *beginning)
{
    uint32_t length = String_LengthS(beginning);

    return String_LengthC(name, count) >= length && same_text(name, beginning, length);
}

/* Looks for a beginning that can be kept as one character. Acorn: 0A83A */
static struct name shorten(const char *name, uint32_t count)
{
    uint32_t length = String_LengthC(name, count);

    for (int i = 0; i < BEGINNINGS; i++) {
        if (GlobalString_BeginsWith(name, count, beginnings[i])) {
            uint32_t removed = String_LengthS(beginnings[i]);

            return (struct name){(uint8_t)(FIRST_BEGINNING + i), name + removed, length - removed};
        }
    }
    return (struct name){0, name, length};
}

/* The length of a name as it is kept. */
static uint32_t kept_length(const struct name *name)
{
    return name->rest_length + (name->beginning != 0);
}

/* Puts back the beginning of a name. Returns false if there isn't room for it.
   DIFFERENT: a program can set a name that begins with character 135 or more, which stands for
   nothing. The original takes a beginning from past the end of its table. This leaves such a name
   as it is. Acorn: 0A8AD */
bool GlobalString_Lengthen(char *name, uint32_t count)
{
    uint8_t first = (uint8_t)name[0];

    if (first < FIRST_BEGINNING || first >= FIRST_BEGINNING + BEGINNINGS) {
        return true;
    }

    const char *beginning = beginnings[first - FIRST_BEGINNING];
    uint32_t beginning_length = String_LengthS(beginning);
    uint32_t rest_length = String_LengthC(name, count) - 1;
    if (beginning_length + rest_length > count) {
        return false;
    }
    for (uint32_t i = 0; i < rest_length; i++) {
        name[i] = name[i + 1];
    }
    name[rest_length] = 0;
    String_ConcatCC(beginning, beginning_length, name, count, name, count);
    return true;
}

/* ---- The store ---- */

/* A name or value in the store: its length, and then its characters. */
static uint8_t *item(uint32_t at)
{
    return (uint8_t *)AT(area) + at;
}

/* Where the next item is. */
uint32_t GlobalString_AfterItem(uint32_t at)
{
    return at + item(at)[0] + 1;
}

static bool is_kept_as(const uint8_t *kept, const struct name *name)
{
    const char *text = (const char *)kept + 1;

    if (kept[0] != kept_length(name)) {
        return false;
    }
    if (name->beginning != 0) {
        if ((uint8_t)*text != name->beginning) {
            return false;
        }
        text++;
    }
    return same_text(text, name->rest, name->rest_length);
}

/* Looks for a name. If it is there, sets *at to its place and returns true. Acorn: 0A93D */
bool GlobalString_Find(const char *name, uint32_t count, uint32_t *at)
{
    const struct name wanted = shorten(name, count);

    for (uint32_t i = 0; i < area_used; i = GlobalString_AfterItem(GlobalString_AfterItem(i))) {
        if (is_kept_as(item(i), &wanted)) {
            *at = i;
            return true;
        }
    }
    return false;
}

/* Removes a name and its value, and moves the ones after them down. Acorn: 0AA19 */
void GlobalString_Remove(uint32_t at)
{
    uint32_t end = GlobalString_AfterItem(GlobalString_AfterItem(at));

    for (uint32_t i = end; i < area_used; i++) {
        *item(at + i - end) = *item(i);
    }
    area_used -= end - at;
}

/* Puts one byte after the last. */
static void append(uint8_t byte)
{
    *item(area_used) = byte;
    area_used++;
}

static void append_text(const char *text, uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        append((uint8_t)text[i]);
    }
}

/* Puts a name and value after the others. Returns false if they are too long, or there isn't room.
   Acorn: 0AA5E */
bool GlobalString_Add(const char *name, uint32_t name_count, const char *value,
                      uint32_t value_count)
{
    const struct name kept = shorten(name, name_count);
    uint32_t name_length = kept_length(&kept);
    uint32_t value_length = String_LengthC(value, value_count);

    if (name_length > LONGEST_ITEM || value_length > LONGEST_ITEM) {
        return false;
    }
    if (name_length + value_length + 2 > area_size - area_used) {
        return false;
    }
    append((uint8_t)name_length);
    if (kept.beginning != 0) {
        append(kept.beginning);
    }
    append_text(kept.rest, kept.rest_length);
    append((uint8_t)value_length);
    append_text(value, value_length);
    return true;
}

/* Copies a name or value from the store. It ends with a zero byte if there is room for one. Returns
   false if the text itself doesn't fit. Acorn: 0AB03 */
bool GlobalString_CopyItem(uint32_t at, char *to, uint32_t count)
{
    const uint8_t *from = item(at);
    uint32_t length = from[0];

    if (length > count) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        to[i] = (char)from[i + 1];
    }
    if (length != count) {
        to[length] = 0;
    }
    return true;
}

/* Allocates the store. Returns false if it can't. Acorn: part of 0A758 */
bool GlobalString_AllocateStore(uint32_t size)
{
    area_used = 0;
    area_size = size;
    return Store_SystemAllocate(&area, (int32_t)size) >= 0;
}

/* Is there an item here, or is this the end? */
bool GlobalString_IsItem(uint32_t at)
{
    return at < area_used;
}
