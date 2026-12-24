/* The names of files, as Panos has them and as they are on the disc. filing_device.h explains the
   difference. */
#include "filing_device.h"

/* ---- From the disc ---- */

/* The characters that Panos allows anywhere in a name. panos/file_name.c has the same. */
static bool is_plain(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '!' ||
           c == '/' || c == '_';
}

/* Can Panos use a name just as it is? One that begins with '_' can only be a directory for an
   extension. */
static bool is_usable(const char *name, bool extension_directories)
{
    uint32_t length = 0;

    if (name[0] == '_' && !extension_directories) {
        return false;
    }
    while (name[length] != 0) {
        if (!is_plain(name[length]) || length == FILING_NAME_COUNT) {
            return false;
        }
        length++;
    }
    return true;
}

/* Gets a name that Panos can use, and that still has any extension after a '/'. */
static void usable_name(const struct filing_device *device, const struct file *file, char *usable)
{
    bool good = is_usable(file->name, device->extension_directories);
    const char *from = good ? file->name : file->short_name;
    uint32_t length = 0;

    for (; from[length] != 0 && length < FILING_NAME_COUNT; length++) {
        bool bad = !is_plain(from[length]) || (!good && length == 0 && from[0] == '_');

        usable[length] = bad ? '!' : from[length];
    }
    usable[length] = 0;
}

/* Gets the name that Panos shows for a file. "shown" has room for FILING_NAME_COUNT characters and
   a zero byte. */
void filing_name_show(const struct filing_device *device, const struct file *file, char *shown)
{
    uint32_t slash = 0;
    uint32_t length = 0;

    usable_name(device, file, shown);
    if (device->extension_directories || file->is_directory) {
        return;
    }
    for (; shown[length] != 0; length++) {
        if (shown[length] == '/') {
            slash = length;
        }
    }
    if (slash != 0 && slash + 1 < length && length - slash - 1 <= 4) {
        shown[slash] = '-';
    }
}

/* Is this the file that a name stands for? */
bool filing_name_matches(const struct filing_device *device, const struct file *file,
                         const char *name, uint32_t length)
{
    char usable[FILING_NAME_COUNT + 1];

    usable_name(device, file, usable);
    return String_EqualNoCaseCC(usable, sizeof usable, name, length);
}

/* ---- To the disc ---- */

/* Changes the extension at the end of a path to what it is on the disc: "Hello-mod" to "_mod.Hello"
   or "Hello/mod". "Hello-" is only "Hello". Returns false if there isn't room. */
bool filing_name_map(const struct filing_device *device, char *path, uint32_t size)
{
    char name[FILING_PATH_SIZE];
    uint32_t length = String_LengthC(path, size);
    uint32_t dash = 0;
    uint32_t start = 0;

    if (!String_FindC(path, size, '-', &dash)) {
        return true;
    }
    if (dash + 1 == length) {
        path[dash] = 0;
        return true;
    }
    if (!device->extension_directories) {
        path[dash] = '/';
        return true;
    }
    if (length + 2 >= size) {
        return false;
    }
    for (uint32_t i = 0; i < dash; i++) {
        if (path[i] == '.') {
            start = i + 1;
        }
    }
    String_ExtractCC(path, size, start, dash, name, sizeof name);
    String_ExtractCC(path, size, dash + 1, length, path + start + 1, size - start - 1);
    path[start] = '_';
    if (name[0] != 0) {
        String_ConcatCC(path, size, ".", 1, path, size);
        String_ConcatCC(path, size, name, sizeof name, path, size);
    }
    return true;
}
