/* The device "store:": finding files. From Panos 1.40, module 48 (1542E to 1556E, 155BB, 15793),
   and module 31 (0C0AF, 0C16C). */
#include "machine.h"
#include "store_device_private.h"

enum {
    LONGEST_PATH = 164,
};

/* ---- Paths ---- */

/* Where the part before a '^' begins, with the dot in front of it. There is nothing before the
   root. */
static uint32_t part_before(const char *path, uint32_t caret)
{
    uint32_t dots = 0;

    for (uint32_t i = caret; i > 0; i--) {
        char c = path[i - 1];

        if (c == '$' || c == '&') {
            return i;
        }
        dots += c == '.' ? 1 : 0;
        if (dots == 2) {
            return i - 1;
        }
    }
    return 0;
}

/* Takes each '^' out of a path, with the part before it. Acorn: 0C0AF */
static void remove_carets(char *path)
{
    char rest[LONGEST_PATH];
    uint32_t caret = 0;

    while (String_FindC(path, STORE_PATH_SIZE, '^', &caret)) {
        uint32_t start = part_before(path, caret);

        String_CopyCC(path + caret + 1, STORE_PATH_SIZE - caret - 1, rest, sizeof rest);
        path[start] = 0;
        String_ConcatCC(path, STORE_PATH_SIZE, rest, sizeof rest, path, STORE_PATH_SIZE);
        caret = 0;
    }
}

/* Makes a whole path, which begins at the root. A '-' at the end is taken off. '&' is the root too.
   FAULT: a '^' is only understood in a path that doesn't begin with the root. In "$.Dir.^" it is a
   name, which isn't there.
   Acorn: 15793 */
result_t StoreDevice_WholePath(const char *data, uint32_t count, char *path)
{
    char given[LONGEST_PATH];
    uint32_t colon = 0;

    if (String_FindC(data, count, ':', &colon)) {
        return StoreDevice_NameError(STORE_ILLEGAL_NAME, data, count);
    }
    String_CopyCC(data, count, given, sizeof given);
    uint32_t length = String_LengthC(given, sizeof given);
    if (length != 0 && given[length - 1] == '-') {
        length--;
        given[length] = 0;
    }
    if (given[0] == '&') {
        const char *from = given[1] == '.' && given[2] == '$' ? given + 2 : given;

        String_CopyCC(from, length + 1, path, STORE_PATH_SIZE);
        path[0] = '$';
        return 0;
    }
    if (given[0] == '$') {
        String_CopyCC(given, sizeof given, path, STORE_PATH_SIZE);
        return 0;
    }
    const char *rest = given;
    if (given[0] == '@') {
        rest = given + 1;
    } else if (length != 0) {
        String_ConcatCC(".", 1, given, sizeof given, given, sizeof given);
    }
    String_ConcatCC(store_device.current_path, STORE_PATH_SIZE, rest, STORE_PATH_SIZE, path,
                    STORE_PATH_SIZE);
    remove_carets(path);
    return 0;
}

/* Is the current directory this one, or inside it? Acorn: 0C16C */
bool StoreDevice_HasCurrent(const char *path)
{
    const char *current = store_device.current_path;
    uint32_t length = String_LengthC(path, STORE_PATH_SIZE);

    return String_LengthC(current, STORE_PATH_SIZE) >= length &&
           String_EqualNoCaseCC(path, length, current, length) &&
           (current[length] == 0 || current[length] == '.');
}

/* ---- Files ---- */

/* Finds a file in the directory *file, and sets *file to it. Returns what it is, as in file.h. The
   root is in every directory, as it comes after the last file. Acorn: 154E0 */
uint32_t StoreDevice_FindIn(address_t *file, const char *name, uint32_t count)
{
    address_t found = StoreDevice_File(*file)->contents;

    while (found != NIL &&
           !String_EqualNoCaseCC(StoreDevice_File(found)->name, STORE_NAME_SIZE, name, count)) {
        found = StoreDevice_File(found)->next;
    }
    if (found == NIL) {
        return FILE_IS_MISSING;
    }
    *file = found;
    return StoreDevice_File(found)->contents == NIL ? FILE_IS_FILE : FILE_IS_DIRECTORY;
}

/* Finds the directory that a path's last part is in, and changes the path to only that part.
   Acorn: 1542E */
result_t StoreDevice_FindDirectory(address_t *directory, char *path, uint32_t count)
{
    char part[STORE_PATH_SIZE];
    uint32_t start = 0;
    uint32_t dot = 0;

    *directory = store_device.current;
    while (String_FindC(path, count, '.', &dot)) {
        String_ExtractCC(path, count, start, dot, part, sizeof part);
        uint32_t kind = StoreDevice_FindIn(directory, part, sizeof part);
        if (kind != FILE_IS_DIRECTORY) {
            String_ExtractCC(path, count, 0, dot, part, sizeof part);
            return StoreDevice_NameError(kind == FILE_IS_FILE ? STORE_NOT_A_DIRECTORY
                                                              : STORE_NO_DIRECTORY,
                                         part, sizeof part);
        }
        dot++;
        start = dot;
    }
    String_ExtractCC(path, count, start, dot, path, count);
    return 0;
}

/* Finds a file, and the directory that it is in. Returns what it is, or an error. Acorn: 1552A */
result_t StoreDevice_Find(address_t *directory, address_t *file, const char *path, uint32_t count)
{
    char name[STORE_PATH_SIZE];

    String_CopyCC(path, count, name, sizeof name);
    result_t result = StoreDevice_FindDirectory(directory, name, sizeof name);
    if (result < 0) {
        return result;
    }
    *file = *directory;
    return (result_t)StoreDevice_FindIn(file, name, sizeof name);
}

/* Checks that a file has these attributes. The root is always locked. Acorn: 155BB */
result_t StoreDevice_CheckAttributes(address_t file, uint32_t wanted)
{
    const struct store_file *found = StoreDevice_File(file);
    uint32_t missing = wanted & ~found->attributes;
    uint32_t code = 0;

    if ((found->attributes & STORE_IS_ROOT) != 0) {
        missing = STORE_NOT_LOCKED;
    }
    if ((missing & STORE_CAN_READ) != 0) {
        code = STORE_CANT_READ;
    } else if ((missing & STORE_CAN_WRITE) != 0) {
        code = STORE_CANT_WRITE;
    } else if ((missing & STORE_NOT_LOCKED) != 0) {
        code = STORE_LOCKED;
    }
    return code == 0 ? 0 : StoreDevice_NameError(code, found->name, STORE_NAME_SIZE);
}
