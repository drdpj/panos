/* The commands of file_tool.c for streams. There can be four, numbered from 0. All the numbers are
   hexadecimal.
     open NAME MODE AS    (r, w or u)    close N    seek N OFFSET    where N    left N
     read N LENGTH    get N    write N TEXT    put N BYTE    flush N    end N */
#include "../../panos/io.h"
#include "file_tool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static stream_t streams[4] = {NIL, NIL, NIL, NIL};

result_t stream_open(char **part)
{
    uint32_t number = (uint32_t)(part[3][0] - '0');
    uint32_t count = (uint32_t)strlen(part[1]) + 1;
    result_t result = 0;

    if (part[2][0] == 'r') {
        result = IO_FindInput(part[1], count);
    } else if (part[2][0] == 'w') {
        result = IO_FindOutput(part[1], count);
    } else {
        result = IO_FindUpdate(part[1], count);
    }
    streams[number] = result < 0 ? NIL : (stream_t)result;
    return result < 0 ? result : 0;
}

static result_t read_block(stream_t stream, uint32_t length)
{
    static char text[LINE_SIZE];
    uint32_t done = 0;
    result_t result = IO_SBlockRead(&done, stream, length, text);

    if (result >= 0 || result == PANOS_ERROR(FACILITY_IO, IO_END_OF_FILE)) {
        (void)fwrite(text, 1, done, stdout); /* after another error the number means nothing */
    }
    printf("\n");
    return result;
}

static result_t show_number(result_t (*get)(uint32_t *number, stream_t stream), stream_t stream)
{
    uint32_t number = 0;
    result_t result = get(&number, stream);

    printf("%x\n", number);
    return result;
}

result_t stream_use(const char *command, char digit, const char *argument)
{
    stream_t stream = streams[digit - '0'];
    uint32_t number = (uint32_t)strtoul(argument, 0, 16);
    uint32_t done;

    if (stream == NIL) {
        return PANOS_ERROR(FACILITY_IO, IO_BAD_STREAM); /* it was never opened */
    }
    switch (command[0]) {
    case 'c':
        return IO_CloseStream(stream);
    case 's':
        return IO_SetFileOffset(stream, number);
    case 'r':
        return read_block(stream, number);
    case 'g':
        return IO_SReadByte(stream);
    case 'p':
        return IO_SWriteByte(stream, number);
    case 'f':
        return IO_SFlushOutput(stream);
    case 'e':
        return IO_EndOfFile(stream);
    case 'l':
        return show_number(IO_BytesOutstanding, stream);
    case 'w':
        if (strcmp(command, "where") == 0) {
            return show_number(IO_GetFileOffset, stream);
        }
        return IO_SBlockWrite(&done, stream, (uint32_t)strlen(argument), argument);
    default:
        (void)fprintf(stderr, "what is %s?\n", command);
        exit(EXIT_FAILURE);
    }
}
