/* Finding which disc a name is on, and its whole path there. */
#include "filing_device.h"

/* ---- Paths ---- */

/* Adds a part to the end of a path. Returns false if it doesn't fit. */
static bool add_part(char *path, uint32_t size, const char *part, uint32_t length)
{
    uint32_t end = String_LengthC(path, size);

    if (end + length + 2 > size) {
        return false;
    }
    path[end] = '.';
    for (uint32_t i = 0; i < length; i++) {
        path[end + 1 + i] = part[i];
    }
    path[end + 1 + length] = 0;
    return true;
}

/* Gets the path of the directory that a file is in. The root is in itself. The two can be the same
   array. */
void filing_place_parent(const char *path, char *parent)
{
    uint32_t end = 0;
    uint32_t i = 0;

    for (; path[i] != 0; i++) {
        if (path[i] == '.') {
            end = i;
        }
        parent[i] = path[i];
    }
    parent[end != 0 ? end : i] = 0;
}

/* How long is the part of a path that begins here? */
static uint32_t part_length(const char *s)
{
    uint32_t length = 0;

    while (s[length] != 0 && s[length] != '.') {
        length++;
    }
    return length;
}

/* Adds what a name says, one part at a time. '$' and '&' are the root, '@' is the current directory
   and '^' goes back to the directory outside. Returns false if the path is too long. */
static bool add_name(const struct filing_device *device, const char *name,
                     struct filing_place *place)
{
    while (*name != 0) {
        uint32_t length = part_length(name);

        if (*name == '$' || *name == '&') {
            String_CopyCC("$", 1, place->path, sizeof place->path);
        } else if (*name == '^') {
            filing_place_parent(place->path, place->path);
        } else if (*name != '@' && !add_part(place->path, sizeof place->path, name, length)) {
            return false;
        }
        name += length;
        if (*name == '.') {
            name++;
        }
    }
    return filing_name_map(device, place->path, sizeof place->path);
}

/* ---- The names on the disc ---- */

/* Looks in a directory for the file that a name stands for. Returns false if there is none. */
static bool find_in_directory(const struct filing_device *device, const struct filing_place *place,
                              const char *name, uint32_t length, struct file *file)
{
    const struct filing_system *system = place->volume->system;

    for (uint32_t i = 0; system->list(place->volume, place->real, i, file) > 0; i++) {
        if (filing_name_matches(device, file, name, length)) {
            return true;
        }
    }
    return false;
}

/* Gets the path with the names that are on the disc. A part that isn't there stays as it is, as it
   may be for a new file. Returns false if it is too long. */
static bool find_real_path(const struct filing_device *device, struct filing_place *place)
{
    struct file file;
    const char *name = place->path + 1; /* after the '$' */

    String_CopyCC(place->path, sizeof place->path, place->real, sizeof place->real);
    if (place->volume->system->find(place->volume, place->real, &file) >= 0) {
        return true;
    }
    String_CopyCC("$", 1, place->real, sizeof place->real);
    while (*name == '.') {
        name++;
        uint32_t length = part_length(name);
        const char *found = name;
        uint32_t found_length = length;

        if (find_in_directory(device, place, name, length, &file)) {
            found = file.name;
            found_length = String_LengthS(file.name);
        }
        if (!add_part(place->real, sizeof place->real, found, found_length)) {
            return false;
        }
        name += length;
    }
    return true;
}

/* ---- Finding a place ---- */

/* Finds where a name leads. "data" is the name without its device. */
result_t filing_place_find(const struct filing_device *device, const char *data, uint32_t count,
                           struct filing_place *place)
{
    char name[FILING_PATH_SIZE];
    const char *rest = name;

    String_CopyCC(data, count, name, sizeof name - 1);
    name[sizeof name - 1] = 0;
    place->drive = device->drive;
    if (rest[0] == ':') {
        place->drive = (uint32_t)(rest[1] - '0');
        rest += rest[2] == '.' ? 3 : 2;
    }
    if (place->drive >= device->drive_count || (rest[0] != 0 && rest == name + 2)) {
        return -FILING_NOT_FOUND;
    }
    place->volume = device->drives[place->drive];
    if (place->drive == device->drive) {
        String_CopyCC(device->directory, sizeof device->directory, place->path, sizeof place->path);
    } else {
        String_CopyCC("$", 1, place->path, sizeof place->path);
    }
    if (rest != name && place->drive == device->drive && rest[0] == 0) {
        String_CopyCC("$", 1, place->path, sizeof place->path); /* ":0" alone is its root */
    }
    if (!add_name(device, rest, place) || !find_real_path(device, place)) {
        return -FILING_BAD_NAME;
    }
    return 0;
}
