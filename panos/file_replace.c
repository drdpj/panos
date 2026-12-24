/* File: making new names from patterns, as for copying "*-old" to "*-new". From Panos 1.40, module
   21. */
#include "file_private.h"
#include "wild.h"

/* Is this a name with '*', '?' or "..." in it?
   FAULT: if the count is 0, there is no last character, and this goes on until it finds a zero
   byte. Acorn: 06D21 */
bool File_IsWild(const char *name, uint32_t count)
{
    uint32_t last = count - 1;

    for (uint32_t i = 0; i <= last && name[i] != 0; i++) {
        if (name[i] == '*' || name[i] == '?') {
            return true;
        }
        if (name[i] == '.' && i + 2 <= last && name[i + 1] == '.' && name[i + 2] == '.') {
            return true;
        }
    }
    return false;
}

/* ---- The parts of names ---- */

/* How many parts are there in a name, up to a length? Dots divide them. Acorn: 068E0 */
static uint32_t count_parts(const char *name, uint32_t length)
{
    uint32_t parts = length != 0;

    for (uint32_t i = 1; i < length; i++) {
        parts += name[i] == '.';
    }
    return parts;
}

/* Where "..." is in a pattern that has one. */
static uint32_t find_ellipsis(const char *pattern)
{
    uint32_t i = 0;

    while (pattern[i] != '.' || pattern[i + 1] != '.' || pattern[i + 2] != '.') {
        i++;
    }
    return i;
}

/* Takes some parts off both ends of a name, and gives what is left. Acorn: 069A9 */
static void middle_of(const char *name, uint32_t before, uint32_t after, char *middle)
{
    uint32_t length = String_LengthC(name, PATH_COUNT);
    uint32_t start = 0;
    uint32_t end = length;

    for (uint32_t i = 0; i < before; i++) {
        do {
            start++;
        } while (name[start - 1] != '.' && start != length);
    }
    for (uint32_t i = 0; i < after && end != 0; i++) {
        do {
            end--;
        } while (name[end] != '.' && end != 0);
    }
    String_ExtractCC(name, PATH_COUNT, start, end, middle, PATH_COUNT);
}

/* Puts parts of a name in the place of "...". Acorn: 06A1A */
static void replace_ellipsis(const char *pattern, const char *middle, char *whole)
{
    char end[FULL_NAME_COUNT];
    uint32_t ellipsis = find_ellipsis(pattern);

    String_ExtractCC(pattern, PATH_COUNT, ellipsis + 3, String_LengthC(pattern, PATH_COUNT), end,
                     sizeof end);
    String_ExtractCC(pattern, PATH_COUNT, 0, ellipsis, whole, FULL_NAME_COUNT);
    File_Join(whole, FULL_NAME_COUNT, middle, PATH_COUNT, whole, FULL_NAME_COUNT);
    File_Join(whole, FULL_NAME_COUNT, end, sizeof end, whole, FULL_NAME_COUNT);
}

/* Finds what "..." stands for in a name. Fails if the name has too few parts. */
static result_t find_middle(const char *pattern, const char *name, char *middle)
{
    uint32_t length = String_LengthC(pattern, PATH_COUNT);
    uint32_t ellipsis = find_ellipsis(pattern);
    uint32_t before = count_parts(pattern, ellipsis);
    uint32_t after = count_parts(pattern + ellipsis + 3, length - ellipsis - 3);

    if (count_parts(name, String_LengthC(name, PATH_COUNT)) < before + after) {
        return File_Error(FILE_NO_WILD_MATCH);
    }
    middle_of(name, before, after, middle);
    return 0;
}

/* ---- Replacing ---- */

/* A pattern or name, in its two parts. */
struct divided {
    char device[PATTERN_DEVICE_COUNT];
    char path[PATH_COUNT];
};

static result_t divide(const char *name, uint32_t count, struct divided *divided)
{
    return File_SplitPattern(name, count, divided->device, divided->path);
}

/* Puts a device in front of a path, which can be in the same array as the result. */
static void add_device(const struct divided *divided, const char *path, uint32_t path_count,
                       char *whole)
{
    String_ConcatCC(divided->device, PATTERN_DEVICE_COUNT, path, path_count, whole,
                    FULL_NAME_COUNT);
}

/* Makes a new name from one that matches the old pattern. If one pattern has "...", so must the
   other. The name is the whole one, as File_Expand gives it. Acorn: 06AE9 */
result_t File_FileReplace(char *text, uint32_t count, uint32_t *length, const char *old,
                          uint32_t old_count, const char *name, uint32_t name_count,
                          const char *new, uint32_t new_count)
{
    struct divided old_parts;
    struct divided new_parts;
    struct divided name_parts;
    char middle[PATH_COUNT];
    char whole_old[FULL_NAME_COUNT];
    char whole_new[FULL_NAME_COUNT];
    char whole_name[FULL_NAME_COUNT];

    result_t result = divide(old, old_count, &old_parts);
    result = result < 0 ? result : divide(new, new_count, &new_parts);
    result = result < 0 ? result : divide(name, name_count, &name_parts);
    result_t dots = result < 0 ? result : File_CountDots(old_parts.device, old_parts.path);
    result = dots < 0 ? dots : File_CountDots(new_parts.device, new_parts.path);
    if (result < 0) {
        return result;
    }
    if (result != dots) {
        return File_Error(FILE_DIFFERENT_WILD);
    }
    add_device(&name_parts, name_parts.path, PATH_COUNT, whole_name);
    if (dots != 0) {
        result = find_middle(old_parts.path, name_parts.path, middle);
        if (result < 0) {
            return result;
        }
        replace_ellipsis(old_parts.path, middle, whole_old);
        replace_ellipsis(new_parts.path, middle, whole_new);
        add_device(&old_parts, whole_old, sizeof whole_old, whole_old);
        add_device(&new_parts, whole_new, sizeof whole_new, whole_new);
        return Wild_Replace(text, count, length, whole_old, sizeof whole_old, name, name_count,
                            whole_new, sizeof whole_new);
    }
    if (count_parts(old_parts.path, String_LengthC(old_parts.path, PATH_COUNT)) !=
        count_parts(name_parts.path, String_LengthC(name_parts.path, PATH_COUNT))) {
        return File_Error(FILE_NO_WILD_MATCH);
    }
    add_device(&old_parts, old_parts.path, PATH_COUNT, whole_old);
    add_device(&new_parts, new_parts.path, PATH_COUNT, whole_new);
    return Wild_Replace(text, count, length, whole_old, sizeof whole_old, whole_name,
                        sizeof whole_name, whole_new, sizeof whole_new);
}
