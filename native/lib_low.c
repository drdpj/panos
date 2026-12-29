/* The C library: files that a program knows by number, as Unix has them. The numbers are those of
   the files in stdio.h, so fdopen and fileno go from one to the other. Nothing waits in a buffer.
 */
#include "library.h"
#include "../panos/file.h"

enum {
    TO_READ = 0, /* for open */
    TO_WRITE = 1,
    TO_UPDATE = 2,
    FROM_START = 0, /* for lseek */
    FROM_HERE = 1,
    FROM_END = 2,
    FAILED = -1,
};

/* The stream with a number, or null if there is no such file. */
static struct library_stream *find(uint32_t number)
{
    return number < MOST_FILES && library_data->streams[number].is_open
               ? &library_data->streams[number]
               : 0;
}

static uint32_t add(result_t stream, uint32_t flags)
{
    if (stream < 0) {
        library_data->error = stream;
        return (uint32_t)FAILED;
    }
    const uint32_t number = library_free_number();
    if (number == MOST_FILES) {
        (void)IO_CloseStream((stream_t)stream);
        return (uint32_t)FAILED;
    }
    library_set_up(number, stream, flags);
    return number;
}

/* A name, and what is to be done. To write is to begin again with an empty file. */
uint32_t lib_open(const uint32_t *arguments)
{
    const char *const name = library_text(arguments[0]);
    const uint32_t length = lib_strlen(arguments);

    switch (arguments[1]) {
    case TO_READ:
        return add(IO_FindInput(name, length), FILE_READING);
    case TO_WRITE:
        return add(IO_FindOutput(name, length), FILE_WRITING);
    case TO_UPDATE:
        return add(IO_FindUpdate(name, length), FILE_READING | FILE_WRITING);
    default:
        return (uint32_t)FAILED;
    }
}

/* Panos has no use for the second argument, which says who may use the file. */
uint32_t lib_creat(const uint32_t *arguments)
{
    const char *const name = library_text(arguments[0]);

    return add(IO_FindOutput(name, lib_strlen(arguments)), FILE_WRITING);
}

uint32_t lib_close(const uint32_t *arguments)
{
    if (!find(arguments[0])) {
        return (uint32_t)FAILED;
    }
    const uint32_t file = ADDRESS_OF(&library_data->files[arguments[0]]);

    return lib_fclose(&file);
}

/* A number, a place and how much. Returns how much there was, which is 0 at the end. */
uint32_t lib_read(const uint32_t *arguments)
{
    const struct library_stream *const from = find(arguments[0]);
    uint32_t done = 0;

    if (!from || (library_data->files[arguments[0]].flags & FILE_READING) == 0) {
        return (uint32_t)FAILED;
    }
    const result_t result = IO_SBlockRead(&done, from->stream, arguments[2], AT(arguments[1]));

    if (result < 0 && done == 0 && IO_EndOfFile(from->stream) != 1) {
        library_data->error = result;
        return (uint32_t)FAILED;
    }
    return done;
}

uint32_t lib_write(const uint32_t *arguments)
{
    const struct library_stream *const to = find(arguments[0]);
    uint32_t done = 0;

    if (!to) {
        return (uint32_t)FAILED;
    }
    const result_t result = IO_SBlockWrite(&done, to->stream, arguments[2], AT(arguments[1]));

    if (result < 0) {
        library_data->error = result;
        return (uint32_t)FAILED;
    }
    return arguments[2];
}

/* A number, a distance, and where that is from. Returns the new place. */
uint32_t lib_lseek(const uint32_t *arguments)
{
    const struct library_stream *const file = find(arguments[0]);
    uint32_t place = arguments[1];
    uint32_t here = 0;
    uint32_t left = 0;

    if (!file || arguments[2] > FROM_END || IO_GetFileOffset(&here, file->stream) < 0 ||
        (arguments[2] == FROM_END && IO_BytesOutstanding(&left, file->stream) < 0)) {
        return (uint32_t)FAILED;
    }
    if (arguments[2] != FROM_START) {
        place += here + left;
    }
    return IO_SetFileOffset(file->stream, place) < 0 ? (uint32_t)FAILED : place;
}

/* Is it the console, or anything else that isn't a disc? */
uint32_t lib_isatty(const uint32_t *arguments)
{
    const struct library_stream *const file = find(arguments[0]);

    return file && !file->is_disc;
}

/* Makes one of stdio.h's files from a number. */
uint32_t lib_fdopen(const uint32_t *arguments)
{
    const struct library_stream *const file = find(arguments[0]);
    const char mode = library_text(arguments[1])[0];

    if (!file) {
        return 0;
    }
    library_set_up(arguments[0], (result_t)file->stream, mode == 'r' ? FILE_READING : FILE_WRITING);
    return ADDRESS_OF(&library_data->files[arguments[0]]);
}

/* Gives a program more memory. On Unix each piece begins where the last one ended, but here it may
   not. */
uint32_t lib_sbrk(const uint32_t *arguments)
{
    const address_t address = library_allocate(arguments[0]);

    return address != 0 ? address : (uint32_t)FAILED;
}
