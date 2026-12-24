/* Wild: patterns that match names. From Panos 1.40, module 49 (16548 to 1692F).

   In a pattern, '*' stands for any characters or none, and '?' for one. Capitals don't matter. */
#include "wild.h"
#include "machine.h"

/* The errors. The names are ours. */
enum {
    WILD_TOO_MANY_STARS = 0,
    WILD_DIFFERENT = 1, /* the two patterns don't have the same '*'s and '?'s */
    WILD_NO_MATCH = 2,
};

enum {
    MOST_STARS = 10,
    X_MATCH_ARGUMENTS = 4,
    X_REPLACE_ARGUMENTS = 8,
};

/* What a '*' stood for. */
struct star {
    uint32_t at; /* where the '*' is in the pattern */
    uint32_t start;
    uint32_t length; /* the part of the name */
};

struct match {
    bool matched;
    uint32_t star_count;
    /* DIFFERENT: these begin as zeros. If a '*' at the end of the pattern stands for nothing, no
       record is made of it, and the original then uses what is on the stack. */
    struct star stars[MOST_STARS];
};

/* Acorn: 1655E */
static result_t wild_error(uint32_t code, const char *text, uint32_t count)
{
    return Error_WithText(FACILITY_WILD, code, text, count);
}

static char capital(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

static uint32_t count_of(char wanted, const char *s, uint32_t length)
{
    uint32_t count = 0;

    for (uint32_t i = 0; i < length; i++) {
        count += s[i] == wanted;
    }
    return count;
}

/* Lets the last '*' that can stand for one more character do so. Sets the places in the pattern and
   the name to go on from. Returns false if there is none. */
static bool stretch(struct match *match, uint32_t length, uint32_t *in_pattern, uint32_t *in_name)
{
    while (match->star_count != 0) {
        struct star *star = &match->stars[match->star_count - 1];

        if (star->start + star->length != length) {
            star->length++;
            *in_pattern = star->at + 1;
            *in_name = star->start + star->length;
            return true;
        }
        match->star_count--;
    }
    return false;
}

/* Matches a name, and says what each '*' stood for. Acorn: 16574 */
static result_t match_parts(const char *pattern, uint32_t pattern_count, const char *name,
                            uint32_t name_count, struct match *match)
{
    const struct match nothing = {.matched = false};
    uint32_t pattern_length = String_LengthC(pattern, pattern_count);
    uint32_t length = String_LengthC(name, name_count);
    uint32_t p = 0;
    uint32_t n = 0;

    *match = nothing;
    if (count_of('*', pattern, pattern_length) > MOST_STARS) {
        return wild_error(WILD_TOO_MANY_STARS, pattern, pattern_count);
    }
    while (n != length) {
        if (p != pattern_length && pattern[p] == '*') {
            const struct star star = {p, n, 0};

            match->stars[match->star_count] = star;
            match->star_count++;
            p++;
        } else if (p != pattern_length &&
                   (pattern[p] == '?' || capital(pattern[p]) == capital(name[n]))) {
            p++;
            n++;
        } else if (!stretch(match, length, &p, &n)) {
            return 0;
        }
    }
    match->matched = p == pattern_length || (p == pattern_length - 1 && pattern[p] == '*');
    return 0;
}

/* Sets *matched to whether a name matches a pattern. Acorn: 1669F */
result_t Wild_Match(uint32_t *matched, const char *pattern, uint32_t pattern_count,
                    const char *name, uint32_t name_count)
{
    struct match match;
    result_t result = match_parts(pattern, pattern_count, name, name_count, &match);

    *matched = match.matched;
    return result;
}

/* Copies the new pattern, with what each '*' stood for in its place. Returns the length. */
static uint32_t fill_stars(char *text, const char *name, const char *new, uint32_t new_length,
                           const struct match *match)
{
    uint32_t length = 0;
    const struct star *star = match->stars;

    for (uint32_t i = 0; i < new_length; i++) {
        if (new[i] != '*') {
            text[length] = new[i];
            length++;
        } else {
            for (uint32_t j = 0; j < star->length; j++) {
                text[length] = name[star->start + j];
                length++;
            }
            star++;
        }
    }
    return length;
}

/* Puts the character that each '?' stood for in its place.
   DIFFERENT: to find what is after the first '*', the original looks at a record that is never set,
   and after the second at the first. So a '?' after a '*' gets the wrong character. */
static void fill_marks(char *text, uint32_t count, const char *name, const char *old,
                       uint32_t old_length, const struct match *match)
{
    uint32_t in_name = 0;
    uint32_t mark = 0;
    const struct star *star = match->stars;

    for (uint32_t i = 0; i < old_length; i++) {
        if (old[i] == '*') {
            in_name += star->length;
            star++;
        } else {
            if (old[i] == '?' && String_FindC(text, count, '?', &mark)) {
                text[mark] = name[in_name];
                mark++;
            }
            in_name++;
        }
    }
}

/* Makes a new name from one that matches the old pattern: what each '*' and '?' stood for is put in
   the new pattern. So "*-old", "Hello-old" and "*-new" make "Hello-new".
   FAULT: if the new name just fits, a zero byte is written after the end of the array.
   FAULT: if a '*' at the end of the old pattern stands for nothing, the length is one too many, as
   no record was made of that '*'. Acorn: 166F3 */
result_t Wild_Replace(char *text, uint32_t count, uint32_t *length, const char *old,
                      uint32_t old_count, const char *name, uint32_t name_count, const char *new,
                      uint32_t new_count)
{
    uint32_t old_length = String_LengthC(old, old_count);
    uint32_t new_length = String_LengthC(new, new_count);
    struct match match;

    if (count_of('?', old, old_length) != count_of('?', new, new_length) ||
        count_of('*', old, old_length) != count_of('*', new, new_length)) {
        return wild_error(WILD_DIFFERENT, new, new_count);
    }
    result_t result = match_parts(old, old_count, name, name_count, &match);
    if (result < 0) {
        return result;
    }
    if (!match.matched) {
        return wild_error(WILD_NO_MATCH, name, name_count);
    }
    *length = new_length - match.star_count;
    for (uint32_t i = 0; i < match.star_count; i++) {
        *length += match.stars[i].length;
    }
    if (*length > count) {
        return PANOS_BUFFER_ERROR(FACILITY_WILD);
    }
    text[fill_stars(text, name, new, new_length, &match)] = 0;
    fill_marks(text, count, name, old, old_length, &match);
    return 0;
}

/* ---- The same, but an error is signalled and not returned ---- */

/* Acorn: 166CC */
bool Wild_XMatch(const char *pattern, uint32_t pattern_count, const char *name, uint32_t name_count)
{
    uint32_t matched = 0;
    result_t result = Wild_Match(&matched, pattern, pattern_count, name, name_count);

    if (result < 0) {
        Handler_SystemSignal(result, X_MATCH_ARGUMENTS);
    }
    return matched != 0;
}

/* Returns the length. Acorn: 168F0 */
uint32_t Wild_XReplace(char *text, uint32_t count, const char *old, uint32_t old_count,
                       const char *name, uint32_t name_count, const char *new, uint32_t new_count)
{
    uint32_t length = 0;
    result_t result =
        Wild_Replace(text, count, &length, old, old_count, name, name_count, new, new_count);

    if (result < 0) {
        Handler_SystemSignal(result, X_REPLACE_ARGUMENTS);
    }
    return length;
}
