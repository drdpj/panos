/* Devices that a program has the driver for. A driver is a procedure, and it gives each stream that
   it opens a procedure too. Panos calls both by their C addresses. So a driver of a program gets
   one of the C procedures here, which calls it, and so does each of its streams.

   What Panos gives them may be out of the program's reach. Then the program gets a copy on its
   stack, and what it changes there is copied back. */
#include "running.h"
#include "running_private.h"

enum {
    MOST_DRIVERS = 4,
    MOST_STREAMS = 16, /* that are open on such devices */
};

/* ---- What is given to them ---- */

/* Something that a program can reach. */
struct shared {
    void *original;
    uint32_t size; /* 0 if it isn't a copy */
    address_t address;
};

static struct shared share(void *original, uint32_t size)
{
    struct shared shared = {.original = original, .address = ADDRESS_OF(original)};

    if (shared.address > CPU_ADDRESS_BITS) {
        shared.size = size;
        shared.address = running_push(original, size);
    }
    return shared;
}

static void copy_back(const struct shared *shared)
{
    const uint8_t *from = AT(shared->address);
    uint8_t *to = shared->original;

    for (uint32_t i = 0; i < shared->size; i++) {
        to[i] = from[i];
    }
}

/* ---- Streams ---- */

/* The procedures that programs have given their streams. */
static struct {
    address_t stream; /* 0 if this isn't used */
    address_t procedure;
} streams[MOST_STREAMS];

static address_t procedure_of(address_t stream)
{
    for (uint32_t i = 0; i < MOST_STREAMS; i++) {
        if (streams[i].stream == stream) {
            return streams[i].procedure;
        }
    }
    return NIL;
}

/* How big what the argument points to is, or 0 if it is only a number. */
static uint32_t size_of_argument(const struct stream *stream, uint32_t function)
{
    switch (function) {
    case STREAM_TYPE:
        return sizeof(struct device_type);
    case STREAM_BLOCK_READ:
    case STREAM_BLOCK_WRITE:
        return stream->parameter;
    default:
        return 0;
    }
}

/* The C procedure of every such stream. */
static result_t call_stream(struct stream *stream, uint32_t function, uintptr_t argument)
{
    const uint32_t sp = running_cpu.sp;
    const uint32_t size = size_of_argument(stream, function);
    const address_t address = ADDRESS_OF(stream);
    const address_t procedure = procedure_of(address);

    if (size == 0) {
        const uint32_t arguments[] = {address, function, (uint32_t)argument};

        return (result_t)running_call(procedure, arguments, 3, LEVEL_PROCEDURE);
    }
    const struct shared shared = share((void *)argument, size);
    const uint32_t arguments[] = {address, function, shared.address};
    const result_t result = (result_t)running_call(procedure, arguments, 3, LEVEL_PROCEDURE);
    copy_back(&shared);
    running_cpu.sp = sp;
    return result;
}

/* Puts the C procedure in the record of a stream that has been opened, and keeps the program's. An
   older stream at the same address has been closed. */
static result_t keep_stream(address_t address)
{
    struct stream *stream = AT(address);
    uint32_t place = MOST_STREAMS;

    for (uint32_t i = 0; i < MOST_STREAMS; i++) {
        if (streams[i].stream == address || (streams[i].stream == 0 && place == MOST_STREAMS)) {
            place = i;
        }
    }
    if (place == MOST_STREAMS) {
        return Device_Error(IO_NO_ROOM);
    }
    streams[place].stream = address;
    streams[place].procedure = stream->procedure;
    stream->procedure = ADDRESS_OF(call_stream);
    return 0;
}

/* ---- Drivers ---- */

static address_t drivers[MOST_DRIVERS]; /* or 0 */

/* What a driver is asked to do, and with what. */
struct request {
    uint32_t function;
    const char *name;
    uint32_t name_count;
    const char *data;
    uint32_t data_count;
    void *parameter;
};

/* How big a parameter is. The functions for files aren't here, as Acorn's programs have none of
   those. Returns false for them. */
static bool find_size(uint32_t function, uint32_t *size)
{
    *size = 0;
    switch (function) {
    case DRIVER_FIND:
        *size = sizeof(struct find);
        return true;
    case DRIVER_TYPE:
        *size = sizeof(struct device_type);
        return true;
    default:
        return function == DRIVER_ADDED || function == DRIVER_REMOVED;
    }
}

static result_t call_driver(uint32_t number, const struct request *request)
{
    const uint32_t sp = running_cpu.sp;
    uint32_t size;

    if (!find_size(request->function, &size)) {
        return Device_ErrorWithText(IO_WRONG_OPERATION, request->name, request->name_count);
    }
    const struct shared shared = share(request->parameter, size);
    const uint32_t arguments[] = {
        request->function,   running_push(request->name, request->name_count),
        request->name_count, running_push(request->data, request->data_count),
        request->data_count, shared.address,
    };
    result_t result = (result_t)running_call(drivers[number], arguments, 6, LEVEL_PROCEDURE);
    copy_back(&shared);
    running_cpu.sp = sp;
    if (request->function == DRIVER_FIND && result >= 0) {
        const struct find *find = request->parameter;

        result = keep_stream(find->stream);
    }
    if (request->function == DRIVER_REMOVED) {
        drivers[number] = 0;
    }
    return result;
}

/* There is a C procedure for each driver, so that it can be told which one it is. */
#define DRIVER(number)                                                                             \
    static result_t driver_##number(uint32_t function, const char *name, uint32_t name_count,      \
                                    const char *data, uint32_t data_count, void *parameter)        \
    {                                                                                              \
        const struct request request = {function, name, name_count, data, data_count, parameter};  \
                                                                                                   \
        return call_driver(number, &request);                                                      \
    }

DRIVER(0)
DRIVER(1)
DRIVER(2)
DRIVER(3)

static const driver_t procedures[MOST_DRIVERS] = {driver_0, driver_1, driver_2, driver_3};

/* For when there are too many. */
static result_t refuse(uint32_t function, const char *name, uint32_t name_count, const char *data,
                       uint32_t data_count, void *parameter)
{
    (void)function;
    (void)data;
    (void)data_count;
    (void)parameter;
    return Device_ErrorWithText(IO_NO_ROOM, name, name_count);
}

driver_t running_driver(address_t procedure)
{
    for (uint32_t i = 0; i < MOST_DRIVERS; i++) {
        if (drivers[i] == 0) {
            drivers[i] = procedure;
            return procedures[i];
        }
    }
    return refuse;
}
