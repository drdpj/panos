/* IO: environments, and the records of streams. From Panos 1.40, module 34 (0DBE4 to 0DED7).

   Each program that runs has an environment of its own. It inherits the selected streams of the
   program that called it, but the streams that it opens are closed when it ends. Its records are
   not given back one by one, as Store gives back everything that the program had. */
#include "device.h"

/* For a message that is a literal: the text and its length. */
#define TEXT(literal) (literal), sizeof(literal) - 1

enum {
    STREAMS_IN_SECTION = 8,
};

/* Room for some streams. When they are all in use, another section is added to the chain. */
struct section {
    address_t next;
    struct stream streams[STREAMS_IN_SECTION];
};

struct environment {
    address_t previous;
    address_t sections;
    /* The streams that were selected when it began. */
    stream_t input;
    stream_t output;
    stream_t control;
    stream_t error;
};

address_t io_environment = NIL;

/* This one stands for "none". Any use of it gives an error. */
stream_t io_null_stream;
stream_t io_input;
stream_t io_output;
stream_t io_control;
stream_t io_error;

static bool first_environment;

/* ---- Records ---- */

struct stream *IO_Stream(stream_t stream)
{
    return AT(stream);
}

static struct environment *current_environment(void)
{
    return AT(io_environment);
}

/* Asks a stream's own procedure to do something. */
result_t IO_CallStream(stream_t stream, uint32_t function, uintptr_t argument)
{
    struct stream *record = IO_Stream(stream);

    return PROCEDURE_AT(stream_procedure_t, record->procedure)(record, function, argument);
}

/* The procedure of a stream that isn't open. Acorn: 0DC25 */
result_t IO_NotOpen(struct stream *stream, uint32_t function, uintptr_t argument)
{
    (void)stream;
    (void)argument;
    return function == STREAM_CLOSE ? 0 : Device_Error(IO_BAD_STREAM);
}

/* Allocates a section with every stream free, or returns NIL. Acorn: 0DC5F */
static address_t new_section(void)
{
    address_t address;

    if (Store_SystemAllocateHere(&address, sizeof(struct section)) < 0) {
        return NIL;
    }
    struct section *section = AT(address);
    section->next = NIL;
    for (int i = 0; i < STREAMS_IN_SECTION; i++) {
        struct stream *stream = &section->streams[i];

        stream->magic = MAGIC_OPEN;
        stream->status = STATUS_FREE;
        stream->procedure = ADDRESS_OF(IO_NotOpen);
        stream->name_length = 0;
        stream->null_stream = io_null_stream;
    }
    return address;
}

/* The nth stream of the current environment, or NIL if it hasn't that many. Acorn: 0DDAF */
stream_t IO_StreamByNumber(uint32_t number)
{
    address_t section = current_environment()->sections;

    for (uint32_t i = number / STREAMS_IN_SECTION; i != 0 && section != NIL; i--) {
        section = ((const struct section *)AT(section))->next;
    }
    if (section == NIL) {
        return NIL;
    }
    return ADDRESS_OF(&((struct section *)AT(section))->streams[number % STREAMS_IN_SECTION]);
}

/* Does the stream belong to the current environment? Acorn: 0DC38 */
bool IO_IsInEnvironment(stream_t stream)
{
    uint32_t number = 0;
    stream_t found;

    do {
        found = IO_StreamByNumber(number);
        number++;
    } while (found != NIL && found != stream);
    return found == stream;
}

/* Returns the first free stream of a section, or null. */
static struct stream *find_free(struct section *section)
{
    for (int i = 0; i < STREAMS_IN_SECTION; i++) {
        if ((section->streams[i].status & STATUS_FREE) != 0) {
            return &section->streams[i];
        }
    }
    return 0;
}

/* Finds a free stream, or makes more. It stays free until a driver opens it. If there is no room,
   returns the null stream. Acorn: 0DDF5 */
stream_t IO_NewStream(void)
{
    address_t address = current_environment()->sections;

    while (address != NIL) {
        struct section *section = AT(address);
        struct stream *stream = find_free(section);

        if (stream) {
            stream->status = STATUS_FREE;
            stream->magic = MAGIC_OPEN;
            stream->procedure = ADDRESS_OF(IO_NotOpen);
            stream->parameter = 0;
            return ADDRESS_OF(stream);
        }
        if (section->next == NIL) {
            section->next = new_section();
        }
        address = section->next;
    }
    return io_null_stream;
}

/* Closes a stream and makes its record free. Does nothing to the null stream. Acorn: 0DE76 */
result_t IO_ReleaseStream(stream_t stream)
{
    struct stream *record = IO_Stream(stream);

    if ((record->status & STATUS_HELD) != 0) {
        return 0;
    }
    result_t result = IO_CallStream(stream, STREAM_CLOSE, 0);
    record->magic = MAGIC_CLOSED;
    record->status = STATUS_FREE;
    record->procedure = ADDRESS_OF(IO_NotOpen);
    if (record->name_length != 0) {
        Storage_Deallocate(&record->name);
        record->name_length = 0;
    }
    record->null_stream = io_null_stream;
    return result;
}

/* Closes every stream of the current environment. Errors are ignored. Acorn: 0DEB6 */
static void release_all_streams(void)
{
    uint32_t number = 0;
    stream_t stream = IO_StreamByNumber(number);

    while (stream != NIL) {
        (void)IO_ReleaseStream(stream);
        number++;
        stream = IO_StreamByNumber(number);
    }
}

/* ---- Environments ---- */

/* Adds the devices, and makes the first stream the null one. */
static void start_first_environment(void)
{
    first_environment = false;
    Device_AddAll();
    io_null_stream = IO_StreamByNumber(0);
    IO_Stream(io_null_stream)->status = STATUS_HELD;
    IO_Stream(io_null_stream)->procedure = ADDRESS_OF(IO_NotOpen);
    io_input = io_null_stream;
    io_output = io_null_stream;
    io_control = io_null_stream;
    io_error = io_null_stream;
}

/* Begins an environment, for a program that is about to run. Acorn: 0DCB3 */
result_t IO_PushEnvironment(void)
{
    address_t address;

    Storage_Allocate(&address, sizeof(struct environment));
    if (address == NIL) {
        return Device_Error(IO_NO_ROOM);
    }
    struct environment *environment = AT(address);
    environment->sections = new_section();
    if (environment->sections == NIL) {
        Storage_Deallocate(&address);
        return Device_Error(IO_NO_ROOM);
    }
    environment->previous = io_environment;
    environment->input = io_input;
    environment->output = io_output;
    environment->control = io_control;
    environment->error = io_error;
    io_environment = address;
    if (first_environment) {
        start_first_environment();
    }
    Device_PushEnvironment();
    return 0;
}

/* Ends an environment: closes its streams, removes its devices, and selects the streams that were
   selected before. If it is the first one, Panos stops. Acorn: 0DD39 */
void IO_PopEnvironment(void)
{
    const struct environment *ended = current_environment();

    if (ended->previous == NIL) {
        Debug_Panic(TEXT("IO.PopEnvironment fails - no saved environment"));
        return;
    }
    Device_PopEnvironment();
    release_all_streams();
    IO_RemoveOwnDevices();
    io_environment = ended->previous;
    io_input = ended->input;
    io_output = ended->output;
    io_control = ended->control;
    io_error = ended->error;
}

/* Starts IO and the device drivers. The heap must be ready. If there is no room, Panos stops.
   DIFFERENT: the original doesn't set the streams, as they are 0 when it is loaded.
   Acorn: 0DBE4 */
void IO_Initialise(void)
{
    io_environment = NIL;
    io_null_stream = 0;
    io_input = 0;
    io_output = 0;
    io_control = 0;
    io_error = 0;
    first_environment = true;
    IO_ForgetDevices();
    Device_Initialise();
    if (IO_PushEnvironment() < 0) {
        Debug_InitialisationFails(TEXT("IO"), TEXT("failed to create I/O environment"));
    }
}
