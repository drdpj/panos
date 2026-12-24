/* The C library: files, a character at a time. Each file is one of Panos's streams. A file on a
   disc has a buffer, and Panos has one too, but this one lets getc and putc in stdio.h do most of
   the work in the program. What goes to the screen doesn't wait in a buffer. */
#include "pascal_library.h"

enum {
    BUFFER_SIZE = 512,
    DISC_FLAG = 32, /* of a device that has files */
};

static struct {
    stream_t stream;
    bool is_open;
    bool is_disc;
    int32_t given_back; /* by ungetc, or NO_CHARACTER */
} streams[MOST_FILES];

struct library_file *library_file(uint32_t address)
{
    return AT(address);
}

/* ---- Opening and closing ---- */

static void set_up(uint32_t number, result_t stream, uint32_t flags, bool is_disc)
{
    if (number >= MOST_FILES) {
        return;
    }
    struct library_file *const file = &library_data->files[number];
    streams[number].stream = (stream_t)stream;
    streams[number].is_open = true;
    streams[number].is_disc = is_disc;
    streams[number].given_back = NO_CHARACTER;
    *file = (struct library_file){.flags = flags, .number = number};
    if (is_disc) {
        file->base = library_allocate(BUFFER_SIZE);
        file->next = file->base;
        file->count = (flags & FILE_WRITING) != 0 ? BUFFER_SIZE : 0;
    }
}

void library_start(struct library_data *data)
{
    library_data = data;
    for (uint32_t i = 0; i < MOST_FILES; i++) {
        streams[i].is_open = false;
    }
    set_up(0, IO_InputStream(), FILE_READING, false);
    set_up(1, IO_OutputStream(), FILE_WRITING, false);
    set_up(2, IO_ErrorStream(), FILE_WRITING, false);
}

/* Writes what is in the buffer. */
static bool flush(struct library_file *file)
{
    const uint32_t number = file->number;

    if ((file->flags & FILE_WRITING) == 0 || !streams[number].is_open) {
        return true;
    }
    if (!streams[number].is_disc) {
        return IO_SFlushOutput(streams[number].stream) >= 0;
    }
    const uint32_t length = file->next - file->base;
    uint32_t done = 0;
    const bool is_good =
        length == 0 || IO_SBlockWrite(&done, streams[number].stream, length, AT(file->base)) >= 0;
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

    if (number >= MOST_FILES || !streams[number].is_open) {
        return false;
    }
    const bool is_good = flush(file);
    streams[number].is_open = false;
    file->flags = 0;
    file->count = 0;
    return (number < 3 || IO_CloseStream(streams[number].stream) >= 0) && is_good;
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
    struct device_type type = {0};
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
    (void)IO_StreamType(&type, (stream_t)stream);
    set_up(number, stream, flags, (type.flags & DISC_FLAG) != 0);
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
    for (uint32_t i = 3; i < MOST_FILES; i++) {
        if (!streams[i].is_open) {
            return open(i, arguments);
        }
    }
    return 0;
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

/* ---- Characters ---- */

void library_put(struct library_file *file, uint32_t c)
{
    const uint32_t number = file->number;

    if (number >= MOST_FILES || (file->flags & FILE_WRITING) == 0) {
        return;
    }
    if (!streams[number].is_disc) {
        file->count = 0;
        if (IO_SWriteByte(streams[number].stream, c & 0xFF) < 0) {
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
    const result_t result =
        IO_SBlockRead(&done, streams[file->number].stream, BUFFER_SIZE, AT(file->base));

    file->next = file->base;
    file->count = (int32_t)done;
    if (done == 0) {
        file->flags |=
            FILE_AT_END |
            (result < 0 && IO_EndOfFile(streams[file->number].stream) <= 0 ? FILE_FAILED : 0);
    }
    return done != 0;
}

int32_t library_get(struct library_file *file)
{
    const uint32_t number = file->number;

    if (number >= MOST_FILES || (file->flags & FILE_READING) == 0) {
        return NO_CHARACTER;
    }
    if (streams[number].given_back != NO_CHARACTER) {
        const int32_t c = streams[number].given_back;

        streams[number].given_back = NO_CHARACTER;
        return c;
    }
    if (!streams[number].is_disc) {
        const result_t c = IO_SReadByte(streams[number].stream);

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
    if (streams[file->number].is_disc && file->next > file->base) {
        file->next--;
        file->count++;
        *(uint8_t *)AT(file->next) = (uint8_t)c;
    } else {
        streams[file->number].given_back = c;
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

/* ---- Places in a file ---- */

uint32_t lib_ftell(const uint32_t *arguments)
{
    const struct library_file *const file = library_file(arguments[0]);
    uint32_t offset = 0;

    if (IO_GetFileOffset(&offset, streams[file->number].stream) < 0) {
        return (uint32_t)NO_CHARACTER;
    }
    return (file->flags & FILE_WRITING) != 0 ? offset + (file->next - file->base)
                                             : offset - (uint32_t)file->count;
}

/* The place is from the start, from here or from the end. */
uint32_t lib_fseek(const uint32_t *arguments)
{
    struct library_file *const file = library_file(arguments[0]);
    const stream_t stream = streams[file->number].stream;
    uint32_t place = arguments[1];

    if (arguments[2] == 1) {
        place += lib_ftell(arguments);
    }
    (void)flush(file);
    if (arguments[2] == 2) {
        uint32_t offset = 0;
        uint32_t left = 0;

        (void)IO_GetFileOffset(&offset, stream);
        (void)IO_BytesOutstanding(&left, stream);
        place += offset + left;
    }
    file->flags &= ~(uint32_t)FILE_AT_END;
    streams[file->number].given_back = NO_CHARACTER;
    if ((file->flags & FILE_READING) != 0) {
        file->count = 0;
        file->next = file->base;
    }
    return IO_SetFileOffset(stream, place) < 0 ? (uint32_t)NO_CHARACTER : 0;
}

uint32_t lib_rewind(const uint32_t *arguments)
{
    const uint32_t start[] = {arguments[0], 0, 0};

    return lib_fseek(start);
}
