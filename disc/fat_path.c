/* FAT: finding files by their paths. A dot in a path divides it, and '/' is a dot in a name. */
#include "fat_private.h"

/* Can this character be in a long name? */
static bool is_name_character(char c)
{
    const char *bad = "\"*:<>?\\|";

    while (*bad && *bad != c) {
        bad++;
    }
    return *bad == 0 && (uint8_t)c >= ' ' && c != 0x7F;
}

/* Copies the next name from a path, and returns what is after it. If it isn't a good name, returns
   a null pointer. */
static const char *next_name(const char *path, char *name)
{
    int length = 0;

    while (*path && *path != '.') {
        if (length == LONGEST_FILE_NAME || !is_name_character(*path)) {
            return 0;
        }
        name[length] = *path == '/' ? '.' : *path;
        length++;
        path++;
    }
    name[length] = 0;
    /* A PC ignores spaces and dots at the end of a name, so they can't be there. */
    return length != 0 && name[length - 1] != '.' && name[length - 1] != ' ' ? path : 0;
}

/* Finds the directory that the last part of a path is in, and gets that last part. */
result_t fat_path_parent(struct fat *fat, const char *path, struct fat_directory *directory,
                         char *name)
{
    if (path[0] != '$' || path[1] != '.') {
        return -FILING_BAD_NAME;
    }

    const char *rest = next_name(path + 2, name);
    fat_directory_start(directory, fat->root_cluster);
    while (rest && *rest == '.') {
        struct fat_entry entry;
        result_t result = fat_entry_find(fat, directory, name, &entry);

        if (result <= 0 || !fat_slot_is_directory(entry.slot)) {
            return result < 0 ? result : -FILING_NOT_FOUND;
        }
        fat_directory_start(directory, fat_slot_cluster(entry.slot));
        rest = next_name(rest + 1, name);
    }
    return rest ? 0 : -FILING_BAD_NAME;
}

/* Finds a file or directory, but not the root. */
result_t fat_path_find(struct fat *fat, const char *path, struct fat_directory *directory,
                       struct fat_entry *entry)
{
    char name[LONGEST_FILE_NAME + 1];
    result_t result = fat_path_parent(fat, path, directory, name);

    if (result >= 0) {
        result = fat_entry_find(fat, directory, name, entry);
        if (result == 0) {
            return -FILING_NOT_FOUND;
        }
    }
    return result < 0 ? result : 0;
}
