/* File: names. From Panos 1.40, module 21. */
#include "file_private.h"

bool file_has_other_names;

/* ---- Checking names ---- */

/* What is known about a name, so far. */
struct name_check {
    bool bad;
    bool part_ended;  /* only a dot can come next, as after '$' */
    bool part_wanted; /* there is nothing after the last dot */
    bool path_begun;  /* '$' can't come any more */
    bool in_extension;
    bool after_other;  /* the last character wasn't a letter or digit */
    bool in_drive;     /* in the number of a drive, such as ":0" */
    bool user_allowed; /* '&' can come here */
    bool has_space;
    uint32_t space; /* where the first space is */
    uint32_t dash;  /* where the last '-' is, or the length */
};

/* The characters that can be anywhere in a name. The original has a set of them. Acorn: 06D8A */
static bool is_plain(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '!' ||
           c == '/' || c == '_';
}

static void check_plain(struct name_check *check, char next)
{
    check->after_other = false;
    if (!check->in_drive) {
        check->user_allowed = false;
        check->path_begun = true;
    } else if (next == '.') {
        check->user_allowed = true;
        check->in_drive = false;
    }
}

/* A character that is a whole part by itself. */
static void check_whole_part(struct name_check *check, bool allowed)
{
    if (!allowed) {
        check->bad = true;
    }
    check->part_ended = true;
    check->path_begun = true;
}

/* '$' is the root, '&' the user's root, '@' the current directory, and '^' the one outside. */
static void check_directory_sign(struct name_check *check, char c, bool is_first)
{
    if (c == '$' && check->path_begun) {
        check->bad = true;
    } else {
        check_whole_part(check, c == '$' || c == '^' || (c == '@' && is_first) ||
                                    (c == '&' && check->user_allowed));
    }
}

static void check_dash(struct name_check *check, uint32_t at)
{
    if (check->after_other) {
        check->bad = true;
    } else {
        check->in_extension = true;
    }
    check->dash = at;
}

static void check_space(struct name_check *check, uint32_t at)
{
    if (!check->has_space) {
        check->has_space = true;
        check->space = at;
    }
}

/* A character that isn't plain. */
static void check_other(struct name_check *check, const char *name, uint32_t at)
{
    char c = name[at];

    if ((check->in_extension || check->in_drive) && c != ' ') {
        check->bad = true;
    }
    switch (c) {
    case '@':
    case '^':
    case '$':
    case '&':
        check_directory_sign(check, c, at == 0);
        break;
    case ':':
        check->bad = check->bad || at != 0 || name[at + 1] == 0;
        check->part_wanted = true;
        check->in_drive = true;
        break;
    case '.':
        check->bad = check->bad || check->part_wanted;
        check->part_wanted = true;
        break;
    case '-':
        check_dash(check, at);
        break;
    case ' ':
        check_space(check, at);
        break;
    default:
        check->bad = true;
        break;
    }
    if (c != '.') {
        check->user_allowed = false;
    }
    check->after_other = true;
}

static void check_character(struct name_check *check, const char *name, uint32_t at, bool logical)
{
    char c = name[at];

    if (c == ' ') {
        check->part_ended = false;
    } else if (check->has_space) {
        check->bad = true;
    }
    if (c == '_' && check->part_wanted && logical) {
        check->bad = true; /* it would look like the directory for an extension */
    }
    if (c == '.') {
        check->part_ended = false;
    } else if (check->part_ended) {
        check->bad = true;
    } else {
        check->part_wanted = false;
    }
    if (is_plain(c)) {
        check_plain(check, name[at + 1]);
    } else {
        check_other(check, name, at);
    }
}

/* Checks that a string could be the name of a file, without its device. In a logical name, no part
   can begin with '_', as the disc keeps extensions in such directories. An empty name is good.
   If there are spaces at the end, they are cut off, in the caller's own array. Acorn: 047F0 */
result_t File_CheckName(char *name, uint32_t count, bool logical)
{
    uint32_t length = String_LengthC(name, count);
    struct name_check check = {
        .part_wanted = true,
        .after_other = true,
        .user_allowed = true,
        .dash = length,
    };

    if (length == 0) {
        return 0;
    }
    for (uint32_t i = 0; i < length; i++) {
        check_character(&check, name, i, logical);
    }
    check.bad = check.bad || check.part_wanted;
    if (!check.bad && check.has_space) {
        name[check.space] = 0;
    }
    if (file_has_other_names) {
        return 0;
    }
    if (check.bad ||
        (int32_t)(String_LengthC(name, count) - check.dash) > (int32_t)EXTENSION_COUNT) {
        return File_NameError(FILE_ILLEGAL_NAME, name, count);
    }
    return 0;
}

/* ---- Putting names together ---- */

/* Puts a name after a directory, with a dot between them if there should be one. The result can go
   in the place of either. The name is ours. Acorn: 06758 */
void File_Join(const char *a, uint32_t a_count, const char *b, uint32_t b_count, char *to,
               uint32_t to_count)
{
    uint32_t length = String_LengthC(a, a_count);
    bool dot = length != 0 && a[length - 1] != ':' && String_LengthC(b, b_count) != 0;

    String_CopyCC(a, a_count, to, to_count);
    if (dot) {
        String_ConcatCC(to, to_count, ".", 2, to, to_count);
    }
    String_ConcatCC(to, to_count, b, b_count, to, to_count);
}

/* Copies a text, or fails if it doesn't fit. Acorn: 04F46 */
static result_t copy_out(const char *from, uint32_t from_count, char *to, uint32_t to_count,
                         uint32_t *length)
{
    *length = String_LengthC(from, from_count);
    if (*length > to_count) {
        *length = 0;
        return PANOS_BUFFER_ERROR(FACILITY_FILE);
    }
    String_CopyCC(from, from_count, to, to_count);
    return 0;
}

/* Gets the whole name of a file, as the disc has it, in two parts: the device, and the path from
   the root. The name is ours. Acorn: 04FCD */
result_t File_FullName(char *device, uint32_t device_count, uint32_t *device_length, char *path,
                       uint32_t path_count, uint32_t *path_length, const char *name, uint32_t count,
                       bool logical)
{
    static const char message[] = "File - device driver fails (FullPathName)";
    char whole[FULL_NAME_COUNT];
    char device_part[DEVICE_PART_COUNT];
    struct driver_text text = {whole, sizeof whole};
    uint32_t colon = 1;
    address_t device_address;

    result_t result =
        File_CallDevice(&device_address, DRIVER_FULL_NAME, name, count, &text, logical);
    if (result < 0) {
        *device_length = 0;
        *path_length = 0;
        return result;
    }
    if (text.count < sizeof whole) {
        whole[text.count] = 0;
    }
    if (!String_FindC(whole, sizeof whole, ':', &colon)) {
        /* Not every driver gives the device. */
        const struct device *found = AT(device_address);

        String_CopyCC(found->name, sizeof found->name, device_part, sizeof device_part);
    } else {
        if (colon > sizeof device_part) {
            Debug_Panic(message, sizeof message - 1);
        }
        String_ExtractCC(whole, sizeof whole, 0, colon, device_part, sizeof device_part);
        String_ExtractCC(whole, sizeof whole, colon + 1, text.count, whole, sizeof whole);
    }
    result = copy_out(device_part, sizeof device_part, device, device_count, device_length);
    if (result < 0) {
        return result;
    }
    return copy_out(whole, sizeof whole, path, path_count, path_length);
}

/* Acorn: 050EB */
result_t File_PhysicalFileName(char *device, uint32_t device_count, uint32_t *device_length,
                               char *path, uint32_t path_count, uint32_t *path_length,
                               const char *name, uint32_t count)
{
    return File_FullName(device, device_count, device_length, path, path_count, path_length, name,
                         count, true);
}
