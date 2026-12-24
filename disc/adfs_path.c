/* ADFS: finding files by their paths. */
#include "adfs_private.h"

/* Can this character be in a name? */
static bool is_name_character(char c)
{
    const char *bad = "\"#$%&*.:@\\^|";

    if (c <= ' ' || c > '~') {
        return false;
    }
    while (*bad) {
        if (*bad == c) {
            return false;
        }
        bad++;
    }
    return true;
}

/* Copies the next name from a path, and returns what is after it. If it isn't a good name, returns
   a null pointer. */
static const char *next_name(const char *path, char *name)
{
    int length = 0;

    while (*path && *path != '.') {
        if (length == ADFS_NAME_LENGTH || !is_name_character(*path)) {
            return 0;
        }
        name[length] = *path;
        length++;
        path++;
    }
    name[length] = 0;
    return length != 0 ? path : 0;
}

/* Reads the directory that the last part of a path is in, and gets that last part. */
result_t adfs_path_parent(struct adfs *adfs, const char *path, char *name)
{
    if (path[0] != '$' || path[1] != '.') {
        return -FILING_BAD_NAME;
    }

    const char *rest = next_name(path + 2, name);
    result_t result = adfs_directory_read(adfs, ADFS_ROOT);
    while (result >= 0 && rest && *rest == '.') {
        uint32_t index;
        struct adfs_entry entry;

        if (!adfs_directory_find(adfs, name, &index)) {
            return -FILING_NOT_FOUND;
        }
        adfs_directory_get(adfs, index, &entry);
        if (!entry.is_directory) {
            return -FILING_NOT_FOUND;
        }
        result = adfs_directory_read(adfs, entry.sector);
        rest = next_name(rest + 1, name);
    }
    if (result < 0) {
        return result;
    }
    return rest ? 0 : -FILING_BAD_NAME;
}

/* Finds a file or directory. The root is a directory too, though it isn't in one. */
result_t adfs_path_find(struct adfs *adfs, const char *path, struct adfs_entry *entry)
{
    static const struct adfs_entry root = {
        .name = "$",
        .length = ADFS_DIRECTORY_SIZE,
        .sector = ADFS_ROOT,
        .attributes = FILE_READ | FILE_WRITE,
        .is_directory = true,
    };
    char name[ADFS_NAME_LENGTH + 1];
    uint32_t index;

    if (path[0] == '$' && path[1] == 0) {
        *entry = root;
        return 0;
    }
    result_t result = adfs_path_parent(adfs, path, name);
    if (result < 0) {
        return result;
    }
    if (!adfs_directory_find(adfs, name, &index)) {
        return -FILING_NOT_FOUND;
    }
    adfs_directory_get(adfs, index, entry);
    return 0;
}
