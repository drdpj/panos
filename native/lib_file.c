/* The C library: files, a character at a time. Each file is one of Panos's streams. A file on a
   disc has a buffer, and Panos has one too, but this one lets getc and putc in stdio.h do most of
   the work in the program. What goes to the screen doesn't wait in a buffer. */
#include "pascal_library.h"

enum {
    BUFFER_SIZE = 512,
    DISC_FLAG = 32, /* of a device that has files */
    FIRST_OWN = 3,  /* the ones before are input, output and errors */
};

struct library_file *library_file(uint32_t address)
{
    return AT(address);
}

/* ---- Opening and closing ---- */

void library_set_up(uint32_t number, result_t stream, uint32_t flags)
{
    struct library_file *const file = &library_data->files[number];
    struct library_stream *const is = &library_data->streams[number];
    struct device_type type = {0};

    (void)IO_StreamType(&type, (stream_t)stream);
    is->stream = (stream_t)stream;
    is->is_open = true;
    is->is_disc = number >= FIRST_OWN && (type.flags & DISC_FLAG) != 0;
    is->given_back = NO_CHARACTER;
    *file = (struct library_file){.flags = flags, .number = number};
    if (is->is_disc) {
        file->base = library_allocate(BUFFER_SIZE);
        file->next = file->base;
        file->count = (flags & FILE_READING) == 0 ? BUFFER_SIZE : 0;
    }
}

/* The three that every program has are Panos's own. */
void library_start_files(void)
{
    library_set_up(0, IO_InputStream(), FILE_READING);
    library_set_up(1, IO_OutputStream(), FILE_WRITING);
    library_set_up(2, IO_ErrorStream(), FILE_WRITING);
}

uint32_t library_free_number(void)
{
    uint32_t number = FIRST_OWN;

    while (number < MOST_FILES && library_data->streams[number].is_open) {
        number++;
    }
    return number;
}

/* Writes what is in the buffer. */
static bool flush(struct library_file *file)
{
    const uint32_t number = file->number;

    if ((file->flags & FILE_WRITING) == 0 || !library_data->streams[number].is_open) {
        return true;
    }
    if (!library_data->streams[number].is_disc) {
        return IO_SFlushOutput(library_data->streams[number].stream) >= 0;
    }
    const uint32_t length = file->next - file->base;
    uint32_t done = 0;
    const bool is_good = length == 0 || IO_SBlockWrite(&done, library_data->streams[number].stream,
                                                       length, AT(file->base)) >= 0;
    file->next = file->base;
    file->count = BUFFER_SIZE;
    if (!is_good) {
        file->flags |= FILE_FAILED;
    }
    return is_good;
}

static bool close(struct library_file *file)
{
    const uint32_t number = file->number;

    if (number >= MOST_FILES || !library_data->streams[number].is_open) {
        return false;
    }
    const bool is_good = flush(file);
    library_data->streams[number].is_open = false;
    file->flags = 0;
    file->count = 0;
    return (number < FIRST_OWN || IO_CloseStream(library_data->streams[number].stream) >= 0) &&
           is_good;
}

void library_finish(void)
{
    pascal_finish();
    for (uint32_t i = 0; i < MOST_FILES; i++) {
        (void)close(&library_data->files[i]);
    }
}

static uint32_t open(uint32_t number, const uint32_t *arguments)
{
    if (number >= MOST_FILES) {
        return 0;
    }
    const char *const name = library_text(arguments[0]);
    const char mode = library_text(arguments[1])[0];
    const uint32_t length = lib_strlen(arguments);
    uint32_t flags = FILE_WRITING;
    result_t stream;

    if (mode == 'r') {
        flags = FILE_READING;
        stream = IO_FindInput(name, length);
    } else if (mode == 'a') {
        stream = IO_FindUpdate(name, length);
    } else {
        stream = IO_FindOutput(name, length);
    }
    if (stream < 0) {
        library_data->error = stream;
        return 0;
    }
    library_set_up(number, stream, flags);
    if (mode == 'a') {
        uint32_t left = 0;
        uint32_t offset = 0;

        (void)IO_BytesOutstanding(&left, (stream_t)stream);
        (void)IO_GetFileOffset(&offset, (stream_t)stream);
        (void)IO_SetFileOffset((stream_t)stream, offset + left);
    }
    return ADDRESS_OF(&library_data->files[number]);
}

uint32_t lib_fopen(const uint32_t *arguments)
{
    return open(library_free_number(), arguments);
}

uint32_t lib_freopen(const uint32_t *arguments)
{
    struct library_file *const file = library_file(arguments[2]);
    const uint32_t number = file->number;

    (void)close(file);
    return open(number, arguments);
}

uint32_t lib_fclose(const uint32_t *arguments)
{
    return close(library_file(arguments[0])) ? 0 : (uint32_t)NO_CHARACTER;
}

uint32_t lib_fflush(const uint32_t *arguments)
{
    return flush(library_file(arguments[0])) ? 0 : (uint32_t)NO_CHARACTER;
}

/* Writes what is in every buffer. The files stay open. */
uint32_t lib_cleanup(const uint32_t *arguments)
{
    (void)arguments;
    for (uint32_t i = 0; i < MOST_FILES; i++) {
        (void)flush(&library_data->files[i]);
    }
    return 0;
}

/* The program knows that the file has ended, or that something failed, and wants to go on. */
uint32_t lib_clearerr(const uint32_t *arguments)
{
    library_file(arguments[0])->flags &= ~(uint32_t)(FILE_AT_END | FILE_FAILED);
    return 0;
}

/* ---- Characters ---- */

void library_put(struct library_file *file, uint32_t c)
{
    const uint32_t number = file->number;

    if (number >= MOST_FILES || (file->flags & FILE_WRITING) == 0) {
        return;
    }
    if (!library_data->streams[number].is_disc) {
        file->count = 0;
        if (IO_SWriteByte(library_data->streams[number].stream, c & 0xFF) < 0) {
            file->flags |= FILE_FAILED;
        }
        return;
    }
    if (file->count <= 0) {
        (void)flush(file);
    }
    *(uint8_t *)AT(file->next) = (uint8_t)c;
    file->next++;
    file->count--;
}

/* Fills the buffer. Returns false at the end of the file. */
static bool fill(struct library_file *file)
{
    uint32_t done = 0;
    const result_t result = IO_SBlockRead(&done, library_data->streams[file->number].stream,
                                          BUFFER_SIZE, AT(file->base));

    file->next = file->base;
    file->count = (int32_t)done;
    if (done == 0) {
        file->flags |= FILE_AT_END |
                       (result < 0 && IO_EndOfFile(library_data->streams[file->number].stream) <= 0
                            ? FILE_FAILED
                            : 0);
    }
    return done != 0;
}

int32_t library_get(struct library_file *file)
{
    const uint32_t number = file->number;

    if (number >= MOST_FILES || (file->flags & FILE_READING) == 0) {
        return NO_CHARACTER;
    }
    if (library_data->streams[number].given_back != NO_CHARACTER) {
        const int32_t c = library_data->streams[number].given_back;

        library_data->streams[number].given_back = NO_CHARACTER;
        return c;
    }
    if (!library_data->streams[number].is_disc) {
        const result_t c = IO_SReadByte(library_data->streams[number].stream);

        file->count = 0;
        if (c < 0) {
            file->flags |= FILE_AT_END;
            return NO_CHARACTER;
        }
        return c == '\r' ? '\n' : c;
    }
    if (file->count <= 0 && !fill(file)) {
        return NO_CHARACTER;
    }
    const int32_t c = *(const uint8_t *)AT(file->next);
    file->next++;
    file->count--;
    return c;
}

void library_unget(struct library_file *file, int32_t c)
{
    if (c == NO_CHARACTER || file->number >= MOST_FILES) {
        return;
    }
    if (library_data->streams[file->number].is_disc && file->next > file->base) {
        file->next--;
        file->count++;
        *(uint8_t *)AT(file->next) = (uint8_t)c;
    } else {
        library_data->streams[file->number].given_back = c;
    }
}

/* getc has taken 1 from the count already, and it was too low. */
uint32_t lib_filbuf(const uint32_t *arguments)
{
    library_file(arguments[0])->count = 0;
    return (uint32_t)library_get(library_file(arguments[0]));
}

uint32_t lib_flsbuf(const uint32_t *arguments)
{
    library_file(arguments[1])->count = 0;
    library_put(library_file(arguments[1]), arguments[0]);
    return arguments[0] & 0xFF;
}
