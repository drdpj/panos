/* The C library: places in a file. */
#include "library.h"

uint32_t lib_ftell(const uint32_t *arguments)
{
    const struct library_file *const file = library_file(arguments[0]);
    uint32_t offset = 0;

    if (IO_GetFileOffset(&offset, library_data->streams[file->number].stream) < 0) {
        return (uint32_t)NO_CHARACTER;
    }
    return (file->flags & FILE_WRITING) != 0 ? offset + (file->next - file->base)
                                             : offset - (uint32_t)file->count;
}

/* The place is from the start, from here or from the end. */
uint32_t lib_fseek(const uint32_t *arguments)
{
    struct library_file *const file = library_file(arguments[0]);
    const stream_t stream = library_data->streams[file->number].stream;
    uint32_t place = arguments[1];

    if (arguments[2] == 1) {
        place += lib_ftell(arguments);
    }
    (void)lib_fflush(arguments);
    if (arguments[2] == 2) {
        uint32_t offset = 0;
        uint32_t left = 0;

        (void)IO_GetFileOffset(&offset, stream);
        (void)IO_BytesOutstanding(&left, stream);
        place += offset + left;
    }
    file->flags &= ~(uint32_t)FILE_AT_END;
    library_data->streams[file->number].given_back = NO_CHARACTER;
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
