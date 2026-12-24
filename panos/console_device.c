/* Console: the driver, which opens its streams. From Panos 1.40, module 47 (147EC to 14A79). */
#include "device.h"

enum {
    FILE_BAD_DEVICE = 8,
};

/* The names of the console. They differ in the modes that they allow, and in whether characters
   are passed on as they are. */
enum {
    CAN_READ = 1u << MODE_INPUT,
    CAN_WRITE = 1u << MODE_OUTPUT,
    CAN_DO_BOTH = 1u << MODE_UPDATE,
};

struct console_device {
    const char *name;
    bool raw;
    uint32_t modes;
    uint32_t flags;
    uint32_t columns;
    uint32_t rows;
};

static const struct console_device console_devices[] = {
    {
        "vdu",
        false,
        CAN_WRITE,
        TYPE_LINES | TYPE_OUTPUT,
        80,
        24,
    },
    {
        "rawvdu",
        true,
        CAN_WRITE,
        TYPE_OUTPUT,
        80,
        24,
    },
    {
        "kb",
        false,
        CAN_READ,
        TYPE_LINES | TYPE_KEYBOARD | TYPE_INPUT,
        0,
        0,
    },
    {
        "rawkb",
        true,
        CAN_READ,
        TYPE_KEYBOARD | TYPE_INPUT,
        0,
        0,
    },
    {
        "bbc",
        true,
        CAN_READ | CAN_WRITE | CAN_DO_BOTH,
        TYPE_KEYBOARD | TYPE_INPUT | TYPE_OUTPUT | TYPE_UPDATE,
        80,
        24,
    },
    {
        "tt",
        false,
        CAN_READ | CAN_WRITE | CAN_DO_BOTH,
        TYPE_LINES | TYPE_KEYBOARD | TYPE_INPUT | TYPE_OUTPUT | TYPE_UPDATE,
        80,
        24,
    },
};

/* Returns null if there is no console device with this name. */
static const struct console_device *find_console_device(const char *name, uint32_t count)
{
    for (unsigned i = 0; i < sizeof console_devices / sizeof *console_devices; i++) {
        const char *device_name = console_devices[i].name;

        if (String_EqualNoCaseCC(device_name, String_LengthS(device_name), name, count)) {
            return &console_devices[i];
        }
    }
    return 0;
}

/* Fills in the record of a new stream. Acorn: 1488C */
static result_t open_stream(const struct console_device *device, const struct find *find)
{
    struct stream *stream = AT(find->stream);
    bool reads = find->mode != MODE_OUTPUT;
    bool writes = find->mode != MODE_INPUT;

    if (!device || find->mode > MODE_UPDATE || (device->modes >> find->mode & 1u) == 0) {
        return Device_Error(IO_WRONG_MODE);
    }
    stream->procedure = ADDRESS_OF(Console_Stream);
    stream->mode = find->mode;
    stream->status = device->raw ? STATUS_RAW : 0;
    stream->reader = ADDRESS_OF(Console_RefuseRead);
    stream->writer = ADDRESS_OF(Console_RefuseWrite);
    if (reads) {
        stream->reader = device->raw ? ADDRESS_OF(Console_GetRaw) : ADDRESS_OF(Console_Get);
    }
    if (writes) {
        stream->writer = device->raw ? ADDRESS_OF(Console_PutRaw) : ADDRESS_OF(Console_Put);
    }
    return 0;
}

/* Acorn: 1499F */
static void describe_device(const struct console_device *device, struct device_type *type)
{
    if (device) {
        type->flags = device->flags;
        type->columns = device->columns;
        type->rows = device->rows;
    }
    type->unknown = 15;
}

/* Acorn: 147EC */
result_t Console_Driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                        uint32_t data_count, void *parameter)
{
    uint32_t hash = 0;

    (void)data;
    (void)data_count;
    if (String_FindC(name, name_count, '#', &hash)) {
        return Error_WithText(FACILITY_FILE, FILE_BAD_DEVICE, name, name_count);
    }
    switch (function) {
    case DRIVER_ADDED:
        Console_ForgetKey();
        return 0;
    case DRIVER_FIND:
        return open_stream(find_console_device(name, name_count), parameter);
    case DRIVER_TYPE:
        describe_device(find_console_device(name, name_count), parameter);
        return 0;
    case DRIVER_REMOVED:
    case DRIVER_LOG_ON:
    case DRIVER_LOG_OFF:
        return 0;
    default:
        return Device_Error(IO_WRONG_OPERATION);
    }
}
