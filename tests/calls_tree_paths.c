/* The paths of the device in calls_tree.c. file_original.py has the same. */
#include "calls.h"

/* Where the last part of a path begins. */
uint32_t calls_last_part(const char *path)
{
    uint32_t start = 0;

    for (uint32_t i = 0; path[i] != 0; i++) {
        if (path[i] == '.') {
            start = i + 1;
        }
    }
    return start;
}

/* Changes "$.dir.Hello-mod" to "$.dir._mod.Hello". This and give_full_name never join a text to the
   front of its own array, as String_ConcatCC would then use the heap. Python doesn't, so a few
   bytes that nothing uses would differ. */
static void move_extension(char *path)
{
    char name[CALLS_LONGEST_PATH];
    char extension[CALLS_LONGEST_PATH];
    uint32_t start = calls_last_part(path);
    uint32_t dash = 0;

    if (!String_FindC(path + start, CALLS_LONGEST_PATH - start, '-', &dash)) {
        return;
    }
    String_ExtractCC(path, CALLS_LONGEST_PATH, start, start + dash, name, sizeof name);
    String_CopyCC(path + start + dash + 1, CALLS_LONGEST_PATH - start - dash - 1, extension,
                  sizeof extension);
    path[start] = 0;
    if (extension[0] != 0) {
        String_ConcatCC(path, CALLS_LONGEST_PATH, "_", 1, path, CALLS_LONGEST_PATH);
        String_ConcatCC(path, CALLS_LONGEST_PATH, extension, sizeof extension, path,
                        CALLS_LONGEST_PATH);
        String_ConcatCC(path, CALLS_LONGEST_PATH, ".", 1, path, CALLS_LONGEST_PATH);
    }
    String_ConcatCC(path, CALLS_LONGEST_PATH, name, sizeof name, path, CALLS_LONGEST_PATH);
}

/* Makes a whole path from the root. */
void calls_whole_path(const char *name, const char *data, uint32_t data_count, char *path)
{
    if (data[0] == '$') {
        String_CopyCC(data, data_count, path, CALLS_LONGEST_PATH);
    } else {
        String_ConcatCC(data[0] == 0 ? "$" : "$.", 2, data, data_count, path, CALLS_LONGEST_PATH);
    }
    if (name[0] != 'f' && name[0] != 'F') {
        move_extension(path);
    }
}
