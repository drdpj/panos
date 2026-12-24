/* File: finding all the files that match a pattern. From Panos 1.40, module 21.

   In a pattern, '*' and '?' stand for characters in one part of the name. "..." stands for any
   directories, or none: "$.Src...*-mod" is every such file in $.Src and in the directories inside
   it. */
#include "file_private.h"
#include "wild.h"

/* What stays the same all through a search. */
struct expansion {
    file_information_visitor_t visitor;
    uintptr_t argument;
    uint32_t without_extensions;
    result_t found;
};

/* ---- Searching ---- */

static result_t visit(struct expansion *expansion, const char *name,
                      const struct directory_information *information)
{
    expansion->found++;
    return expansion->visitor(name, String_LengthC(name, FULL_NAME_COUNT), information,
                              expansion->argument);
}

/* Visits the file that a pattern without '*' names. If there isn't one, that isn't an error. */
static result_t visit_one(struct expansion *expansion, const char *name, bool logical)
{
    struct directory_information information;
    result_t kind =
        File_Information(&information.file, &information.date, name, FULL_NAME_COUNT, logical);

    if (kind < 0) {
        return 0;
    }
    information.is_directory = kind == FILE_IS_DIRECTORY;
    return visit(expansion, name, &information);
}

static bool matches(const char *pattern, const char *name)
{
    uint32_t matched = 0;

    return Wild_Match(&matched, pattern, PATH_COUNT, name, FILE_NAME_COUNT) >= 0 && matched != 0;
}

/* Visits the files of a directory that match one part of a pattern. An empty part matches all. */
static result_t visit_matching(struct expansion *expansion, const char *directory,
                               const char *pattern, bool logical)
{
    struct directory_information information;
    address_t handle;
    char name[FILE_NAME_COUNT];
    char path[FULL_NAME_COUNT];
    uint32_t length;
    result_t count =
        File_ReadDirectory(&handle, directory, FULL_NAME_COUNT, 1, expansion->without_extensions,
                           pattern, PATH_COUNT, logical);
    result_t result = count;

    if (count < 0) {
        return count;
    }
    for (uint32_t i = 1; result >= 0 && i <= (uint32_t)count; i++) {
        result = File_GetDirEntry(name, sizeof name, &length, &information, i, handle);
        if (result >= 0 && (pattern[0] == 0 || matches(pattern, name))) {
            File_Join(directory, FULL_NAME_COUNT, name, sizeof name, path, sizeof path);
            result = visit(expansion, path, &information);
        }
    }
    result_t ended = File_EndDirRead(handle);
    return result < 0 ? result : ended;
}

static result_t search(struct expansion *expansion, const char *start, enum any_depth depth,
                       const char *start_pattern, bool logical);

/* Goes on with the search in the directories inside this one: with the rest of the pattern in those
   that match its first part, and with all of it if there was "...". */
/* NOLINTNEXTLINE(misc-no-recursion) */
static result_t search_inside(struct expansion *expansion, const char *directory,
                              enum any_depth depth, const char *pattern, const char *first,
                              const char *rest, bool logical)
{
    struct directory_information information;
    address_t handle;
    char name[FILE_NAME_COUNT];
    char path[FULL_NAME_COUNT];
    uint32_t length;
    result_t count = File_ReadDirectory(&handle, directory, FULL_NAME_COUNT, 1, 1, "", 1, logical);
    result_t result = 0;

    if (count < 0) {
        return count;
    }
    for (uint32_t i = 1; result >= 0 && i <= (uint32_t)count; i++) {
        result = File_GetDirEntry(name, sizeof name, &length, &information, i, handle);
        if (result < 0 || !information.is_directory) {
            continue;
        }
        File_Join(directory, FULL_NAME_COUNT, name, sizeof name, path, sizeof path);
        if (rest && matches(first, name)) {
            result = search(expansion, path, THIS_DIRECTORY, rest, false);
        }
        if (result >= 0 && depth != THIS_DIRECTORY) {
            result = search(expansion, path, depth, pattern, false);
        }
    }
    result_t ended = File_EndDirRead(handle);
    return result < 0 ? result : ended;
}

/* Searches a directory. Acorn: 06243 */
/* NOLINTNEXTLINE(misc-no-recursion) */
static result_t search(struct expansion *expansion, const char *start, enum any_depth depth,
                       const char *start_pattern, bool logical)
{
    char directory[FULL_NAME_COUNT];
    char pattern[PATH_COUNT];
    char first[PATH_COUNT] = "";
    char rest[PATH_COUNT];
    bool more = false;

    String_CopyCC(start, FULL_NAME_COUNT, directory, sizeof directory);
    String_CopyCC(start_pattern, PATH_COUNT, pattern, sizeof pattern);
    if (File_TakePlainParts(directory, &depth, pattern)) {
        return visit_one(expansion, directory, logical);
    }
    if (File_Kind(directory, sizeof directory) != FILE_IS_DIRECTORY) {
        return 0;
    }
    if (depth != EVERYTHING) {
        more = File_DividePattern(pattern, first, rest);
    }
    if (!more) {
        result_t result = visit_matching(expansion, directory, first, logical);

        if (result < 0 || depth == THIS_DIRECTORY) {
            return result < 0 ? result : 0;
        }
    }
    return search_inside(expansion, directory, depth, pattern, first, more ? rest : 0, logical);
}

/* ---- For programs ---- */

/* Acorn: 06597 */
static result_t expand(const char *name, uint32_t count, struct expansion *expansion)
{
    char device[PATTERN_DEVICE_COUNT];
    char directory[FULL_NAME_COUNT];
    char pattern[PATH_COUNT];
    result_t result = File_SplitPattern(name, count, device, pattern);

    if (result >= 0) {
        result = File_CountDots(device, pattern);
    }
    if (result < 0) {
        return result;
    }
    String_CopyCC(device, sizeof device, directory, sizeof directory);
    result = search(expansion, directory, THIS_DIRECTORY, pattern, true);
    return result < 0 ? result : expansion->found;
}

/* A visitor that doesn't want the information, and its argument. */
struct plain_visitor {
    file_visitor_t visitor;
    uintptr_t argument;
};

/* Acorn: 0661D */
static result_t call_plain_visitor(const char *name, uint32_t count,
                                   const struct directory_information *information,
                                   uintptr_t argument)
{
    const struct plain_visitor *plain = (const struct plain_visitor *)argument;

    (void)information;
    return plain->visitor(name, count, plain->argument);
}

/* Visits every file that matches a pattern. Returns how many there are. Acorn: 06636 */
result_t File_Expand(const char *name, uint32_t count, file_visitor_t visitor, uintptr_t argument,
                     uint32_t without_extensions)
{
    const struct plain_visitor plain = {visitor, argument};
    struct expansion expansion = {
        .visitor = call_plain_visitor,
        .argument = (uintptr_t)&plain,
        .without_extensions = without_extensions,
    };

    return expand(name, count, &expansion);
}

/* Acorn: 06669 */
result_t File_ExpandWithInfo(const char *name, uint32_t count, file_information_visitor_t visitor,
                             uintptr_t argument, uint32_t without_extensions)
{
    struct expansion expansion = {
        .visitor = visitor,
        .argument = argument,
        .without_extensions = without_extensions,
    };

    return expand(name, count, &expansion);
}
