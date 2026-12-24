/* File: taking apart the patterns that file_expand.c looks for. From Panos 1.40, module 21. */
#include "file_private.h"

static bool is_ellipsis(const char *s)
{
    return s[0] == '.' && s[1] == '.' && s[2] == '.';
}

/* Divides a pattern into its device, with a colon, and the rest. If there is no device, that part
   is empty. Acorn: 067C5 */
result_t File_SplitPattern(const char *name, uint32_t count, char *device, char *pattern)
{
    struct parts parts = {
        .name = device,
        .name_count = PATTERN_DEVICE_COUNT,
        .data = pattern,
        .data_count = PATH_COUNT,
    };
    result_t result = Device_Split(name, count, &parts, false, false, false);

    if (result < 0) {
        return result;
    }
    if (parts.flag != 0) {
        String_ConcatCC(device, PATTERN_DEVICE_COUNT, ":", 2, device, PATTERN_DEVICE_COUNT);
    } else {
        device[0] = 0;
    }
    return 0;
}

static result_t pattern_error(uint32_t code, const char *device, const char *pattern)
{
    char whole[FULL_NAME_COUNT];

    String_ConcatCC(device, PATTERN_DEVICE_COUNT, pattern, PATH_COUNT, whole, sizeof whole);
    return File_NameError(code, whole, sizeof whole);
}

/* Counts the "..."s in a pattern. There can be at most one, and two dots alone are wrong.
   Acorn: 0681A */
result_t File_CountDots(const char *device, const char *pattern)
{
    uint32_t length = String_LengthC(pattern, PATH_COUNT);
    result_t found = 0;

    for (uint32_t i = 0; i + 2 <= length;) {
        if (pattern[i] == '.' && pattern[i + 1] == '.') {
            if (i + 2 == length || pattern[i + 2] != '.') {
                return pattern_error(FILE_EMPTY_PART, device, pattern);
            }
            found++;
            if (found > 1) {
                return pattern_error(FILE_TWO_WILD_PATHS, device, pattern);
            }
            i += 3;
        }
        do {
            i++;
        } while (i < length && pattern[i] != '.');
    }
    return found;
}

/* Moves the parts at the start of a pattern that aren't wild to the end of the directory. Returns
   true if that was all of it. Then "directory" is the name of a file. Acorn: 060CC */
bool File_TakePlainParts(char *directory, enum any_depth *depth, char *pattern)
{
    char part[FULL_NAME_COUNT];
    uint32_t length = String_LengthC(pattern, PATH_COUNT);
    uint32_t last_dot = 0;

    if (*depth != THIS_DIRECTORY) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (i + 2 < length && is_ellipsis(pattern + i)) {
            if (i != 0) {
                String_ExtractCC(pattern, PATH_COUNT, 0, i, part, sizeof part);
                File_Join(directory, FULL_NAME_COUNT, part, sizeof part, directory,
                          FULL_NAME_COUNT);
            }
            *depth = EVERYTHING;
            if (i + 3 < length) {
                *depth = ANY_DIRECTORY;
                String_ExtractCC(pattern, PATH_COUNT, i + 3, length, pattern, PATH_COUNT);
            }
            return false;
        }
        if (pattern[i] == '.') {
            last_dot = i;
        } else if (pattern[i] == '?' || pattern[i] == '*') {
            if (last_dot != 0) {
                String_ExtractCC(pattern, PATH_COUNT, 0, last_dot, part, sizeof part);
                File_Join(directory, FULL_NAME_COUNT, part, sizeof part, directory,
                          FULL_NAME_COUNT);
                String_ExtractCC(pattern, PATH_COUNT, last_dot + 1, length, pattern, PATH_COUNT);
            }
            return false;
        }
    }
    File_Join(directory, FULL_NAME_COUNT, pattern, PATH_COUNT, directory, FULL_NAME_COUNT);
    return true;
}

/* Divides a pattern into its first part and what is after it. Returns false if there is nothing
   after it, so that the first part is for files and not for directories. */
bool File_DividePattern(const char *pattern, char *first, char *rest)
{
    uint32_t length = String_LengthC(pattern, PATH_COUNT);
    uint32_t dot = 0;

    if (!String_FindC(pattern, PATH_COUNT, '.', &dot)) {
        String_CopyCC(pattern, PATH_COUNT, first, PATH_COUNT);
        return false;
    }
    String_ExtractCC(pattern, PATH_COUNT, 0, dot, first, PATH_COUNT);
    bool ellipsis = dot + 2 < length && is_ellipsis(pattern + dot);
    String_ExtractCC(pattern, PATH_COUNT, ellipsis ? dot : dot + 1, length, rest, PATH_COUNT);
    return !ellipsis || dot + 3 != length;
}
