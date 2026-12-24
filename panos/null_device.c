/* The null device, "null:". What is written to it is lost, and there is nothing to read.
   From Panos 1.40, module 46 (146E4 to 147EB). */
#include "device.h"

/* Acorn: 1475B */
result_t Null_Stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    static const uint32_t flags[] = {
        [MODE_INPUT] = TYPE_NULL | TYPE_INPUT,
        [MODE_OUTPUT] = TYPE_NULL | TYPE_OUTPUT,
        [MODE_UPDATE] = TYPE_NULL | TYPE_UPDATE,
    };

    switch (function) {
    case STREAM_TYPE: {
        struct device_type *type = (struct device_type *)argument;

        if (stream->mode <= MODE_UPDATE) {
            type->flags = flags[stream->mode];
        }
        type->columns = 0;
        type->rows = 0;
        return 0;
    }
    case STREAM_READ:
    case STREAM_CURRENT:
    case STREAM_BLOCK_READ:
        stream->parameter = 0;
        return Device_Error(stream->mode == MODE_OUTPUT ? IO_WRONG_OPERATION : IO_END_OF_FILE);
    case STREAM_WRITE:
    case STREAM_BLOCK_WRITE:
        return stream->mode == MODE_INPUT ? Device_Error(IO_WRONG_OPERATION) : 0;
    default:
        return 0;
    }
}

static void open_stream(const struct find *find)
{
    struct stream *stream = AT(find->stream);

    stream->procedure = ADDRESS_OF(Null_Stream);
    stream->mode = find->mode;
    stream->status = STATUS_END;
}

static void describe(struct device_type *type)
{
    type->flags = TYPE_NULL | TYPE_UPDATE | TYPE_OUTPUT | TYPE_INPUT;
    type->columns = 0;
    type->rows = 0;
    type->unknown = 15;
}

/* Acorn: 146E4 */
result_t Null_Driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                     uint32_t data_count, void *parameter)
{
    (void)name;
    (void)name_count;
    (void)data;
    (void)data_count;
    switch (function) {
    case DRIVER_FIND:
        open_stream(parameter);
        return 0;
    case DRIVER_LOAD:
        ((uint32_t *)parameter)[1] = 0;
        return 0;
    case DRIVER_TYPE:
        describe(parameter);
        return 0;
    case DRIVER_ADDED:
    case DRIVER_REMOVED:
    case DRIVER_SAVE:
    case DRIVER_LOG_ON:
    case DRIVER_LOG_OFF:
        return 0;
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}
