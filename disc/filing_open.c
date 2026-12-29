/* The table of files that are open. */
#include "filing_open.h"
#include "filing_device.h"

enum {
    MOST_OPEN = 16,
    ZEROS = 512, /* how many are written at once */
};

/* The errors that only open files have. The names are ours. */
enum {
    FILE_ALREADY_OPEN = 0x16,
    FILE_TOO_MANY_OPEN = 0x17,
};

struct open_file {
    struct volume *volume; /* null if this place is free */
    bool writes;
    char path[FILING_REAL_SIZE];
};

static struct open_file files[MOST_OPEN];

/* ---- The table ---- */

/* Is a path the same as another, or inside it? */
static bool is_inside(const char *path, const char *directory)
{
    uint32_t length = String_LengthS(directory);

    return String_LengthS(path) >= length && (path[length] == 0 || path[length] == '.') &&
           String_EqualNoCaseCC(path, length, directory, length);
}

bool filing_is_open(const struct volume *volume, const char *path)
{
    for (uint32_t i = 0; i < MOST_OPEN; i++) {
        if (files[i].volume == volume && is_inside(files[i].path, path)) {
            return true;
        }
    }
    return false;
}

/* May this file be opened now? */
static bool is_allowed(const struct volume *volume, const char *path, bool writes)
{
    for (uint32_t i = 0; i < MOST_OPEN; i++) {
        if (files[i].volume == volume && (writes || files[i].writes) &&
            is_inside(files[i].path, path)) {
            return false;
        }
    }
    return true;
}

result_t filing_open(struct volume *volume, const char *path, bool writes)
{
    uint32_t count = String_LengthS(path) + 1;

    if (!is_allowed(volume, path, writes)) {
        return Error_WithText(FACILITY_FILE, FILE_ALREADY_OPEN, path, count);
    }
    for (uint32_t i = 0; i < MOST_OPEN; i++) {
        if (!files[i].volume) {
            const result_t result =
                volume->system->open ? volume->system->open(volume, path, writes) : 0;

            if (result < 0) {
                return result;
            }
            files[i].volume = volume;
            files[i].writes = writes;
            String_CopyCC(path, count, files[i].path, sizeof files[i].path);
            return (result_t)i + 1;
        }
    }
    return Error_WithText(FACILITY_FILE, FILE_TOO_MANY_OPEN, "", 1);
}

result_t filing_open_close(uint32_t number)
{
    struct open_file *open = &files[number - 1];

    if (open->volume->system->close) {
        open->volume->system->close(open->volume, open->path, open->writes);
    }
    open->volume = 0;
    return 0;
}

/* ---- Reading and writing ---- */

static result_t error_for(const struct open_file *open, result_t error)
{
    return filing_error(error, open->path, sizeof open->path);
}

result_t filing_open_length(uint32_t number, uint32_t *length)
{
    const struct open_file *open = &files[number - 1];
    struct file file;
    result_t result = open->volume->system->find(open->volume, open->path, &file);

    if (result < 0) {
        return error_for(open, result);
    }
    *length = file.length;
    return 0;
}

result_t filing_open_read(uint32_t number, uint32_t offset, uint32_t length, void *to,
                          uint32_t *done)
{
    const struct open_file *open = &files[number - 1];
    uint32_t size = 0;
    result_t result = filing_open_length(number, &size);

    *done = 0;
    if (result < 0 || offset >= size) {
        return result;
    }
    if (length > size - offset) {
        length = size - offset;
    }
    result = open->volume->system->read(open->volume, open->path, offset, length, to);
    if (result < 0) {
        return error_for(open, result);
    }
    *done = length;
    return 0;
}

/* Makes a file longer, with zeros. */
static result_t add_zeros(const struct open_file *open, uint32_t from, uint32_t to)
{
    static const uint8_t zeros[ZEROS];

    while (from < to) {
        uint32_t count = to - from < ZEROS ? to - from : ZEROS;
        result_t result = open->volume->system->write(open->volume, open->path, from, count, zeros);

        if (result < 0) {
            return result;
        }
        from += count;
    }
    return 0;
}

result_t filing_open_write(uint32_t number, uint32_t offset, uint32_t length, const void *from)
{
    const struct open_file *open = &files[number - 1];
    uint32_t size = 0;
    result_t result = filing_open_length(number, &size);

    if (result < 0) {
        return result;
    }
    result = add_zeros(open, size, offset);
    if (result >= 0) {
        result = open->volume->system->write(open->volume, open->path, offset, length, from);
    }
    return result < 0 ? error_for(open, result) : 0;
}
