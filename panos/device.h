/* What IO and the device drivers share.

   There are two kinds of procedure. A driver opens streams on a device, and tells about it. A
   stream procedure then reads and writes one stream. Each has a number that says what to do.

   The records are in the heap, with the same layout as in Panos 1.40. So addresses and procedures
   in them have 32 bits. PROCEDURE_AT turns one back into a procedure. */
#ifndef DEVICE_H
#define DEVICE_H

#include "io.h"
#include "machine.h"

#define PROCEDURE_AT(type, address) ((type)(uintptr_t)AT(address))

enum {
    DEVICE_NAME_SIZE = 10, /* a name that is this long has no zero byte at its end */
    /* Arrays for the two parts of a name such as "adfs:report". */
    DEVICE_PART_COUNT = 29,
    DATA_PART_COUNT = 134,
};

/* ---- Drivers ---- */

/* The functions of a driver, and what the parameter is for each. Those from 3 up are for files.
   Only File calls them, except for DRIVER_TYPE. */
enum {
    DRIVER_ADDED = 0,            /* the device has been added */
    DRIVER_REMOVED = 1,          /* the device has gone */
    DRIVER_FIND = 2,             /* open a stream. The parameter is a struct find */
    DRIVER_LOAD = 3,             /* a struct driver_block */
    DRIVER_SAVE = 4,             /* the same */
    DRIVER_CREATE_FILE = 5,      /* a uint32_t, for the length */
    DRIVER_CREATE_DIRECTORY = 6, /* a uint32_t: how many files it should have room for */
    DRIVER_DELETE = 7,           /* nothing */
    DRIVER_RENAME = 8,           /* a struct driver_text, with the new name */
    DRIVER_GET_INFORMATION = 9,  /* a struct driver_information, to be filled in */
    DRIVER_SET_INFORMATION = 10, /* the same */
    DRIVER_GET_DIRECTORY = 11,   /* a struct driver_text, to be filled in */
    DRIVER_SET_DIRECTORY = 12,   /* nothing */
    DRIVER_LIST = 13,            /* an address_t, to be set to a list of struct listed_file */
    DRIVER_TYPE = 14,            /* a struct device_type, to be filled in */
    DRIVER_FILE_ADDRESS = 15,    /* a struct driver_block, to be filled in */
    DRIVER_FULL_NAME = 16,       /* a struct driver_text, to be filled in */
    DRIVER_LOG_ON = 17,          /* nothing. The user's name is in place of the file's */
    DRIVER_LOG_OFF = 18,         /* the same */
};

/* What DRIVER_FIND is given. The driver fills in the record of the stream. */
struct find {
    uint32_t mode;
    stream_t stream;
};

struct driver_block {
    address_t address;
    uint32_t length;
};

/* If it is to be filled in, "count" is the room for it at first, and then its length. The original
   had the address of the text. A pointer works in the tests too, whose stack is out of reach. */
struct driver_text {
    char *text;
    uint32_t count;
};

struct driver_information {
    uint32_t kind; /* as in file.h. It isn't used when information is set */
    uint32_t length;
    uint32_t attributes;
    uint32_t date[2];
    address_t load;
    address_t execute;
};

/* What DRIVER_LIST gives for each file. The records are in the heap, and File gives them back. */
struct listed_file {
    address_t next; /* or NIL */
    char name[15];  /* as the disc has it */
    char unused;
    uint32_t is_directory;
    address_t load;
    address_t execute;
    uint32_t length;
    uint32_t attributes;
    uint32_t date[2]; /* a time stamp, or 0 */
};

struct device {
    char name[DEVICE_NAME_SIZE];
    char unused[6];
    address_t driver;
    address_t environment; /* the one that it was added in, which can remove it */
    address_t next;        /* or NIL */
};

/* ---- Streams ---- */

/* How a stream is open. */
enum mode {
    MODE_INPUT = 0,
    MODE_OUTPUT = 1,
    MODE_UPDATE = 2,
    MODE_ANY = 3, /* only for choosing the control and error streams */
};

/* What a stream procedure is asked to do. */
enum {
    STREAM_TYPE = 0, /* the argument is a struct device_type */
    STREAM_CLOSE = 1,
    STREAM_READ = 2,
    STREAM_CURRENT = 3, /* read a byte, and leave it to be read again */
    STREAM_WRITE = 4,   /* the argument is the byte */
    STREAM_FLUSH = 5,
    STREAM_BLOCK_READ = 6, /* the argument is a buffer. The stream's parameter is its length */
    STREAM_BLOCK_WRITE = 7,
    STREAM_GET_OFFSET = 8,
    STREAM_SET_OFFSET = 9, /* the argument is the offset */
    STREAM_AVAILABLE = 10,
};

/* The status of a stream. */
enum {
    STATUS_FREE = 1u << 0,
    STATUS_HELD = 1u << 1,  /* never close it: it is the null stream */
    STATUS_END = 1u << 2,   /* the end of the file has been read */
    STATUS_RAW = 1u << 3,   /* for the console */
    STATUS_WHOLE = 1u << 3, /* for a file: all of it is in the buffer, and it isn't open any more */
};

/* These are in a stream's record while it is open, and after it is closed. */
enum {
    MAGIC_OPEN = 0x6D6A7321,
    MAGIC_CLOSED = 0x1237A6D6,
};

/* The buffer of a stream on a file. file_stream.c explains it. */
struct stream_buffer {
    uint32_t position;
    uint32_t valid;
    uint32_t offset;
    address_t address;
    uint32_t size;
};

struct stream {
    address_t name; /* in the heap, such as "tt:" */
    uint32_t name_length;
    address_t procedure;
    uint32_t status;
    uint32_t mode;
    stream_t null_stream; /* the original sets this, but IO never reads it */
    uint32_t parameter;   /* passes a second number to the stream procedure, and back */
    uint32_t magic;
    address_t device;

    /* The rest is for the driver. */
    struct stream_buffer buffer;
    uint32_t handle;

    union {
        struct { /* for the console: a reader_t and a writer_t */
            address_t reader;
            address_t writer;
        };

        struct { /* for a file: its number, and a word that is always NIL here */
            uint32_t file;
            address_t file_unused;
        };
    };
};

/* The argument is a number or a pointer. */
typedef result_t (*stream_procedure_t)(struct stream *stream, uint32_t function,
                                       uintptr_t argument);
typedef result_t (*reader_t)(bool take);
typedef result_t (*writer_t)(uint8_t c);

/* ---- Procedures that IO and the drivers share ---- */

/* device.c */
void Device_Initialise(void);
void Device_AddAll(void);
void Device_PushEnvironment(void);
void Device_PopEnvironment(void);
void Device_ResetConsole(void);
void Device_SetDefault(address_t device);
result_t Device_Error(uint32_t code);
result_t Device_ErrorWithText(uint32_t code, const char *text, uint32_t count);
result_t Device_SetTabs(const char *stops, uint32_t count);
bool Device_IsTab(uint32_t column);
void Device_GetTabs(char *stops, uint32_t count);

/* device_name.c */
struct parts {
    address_t device; /* found from the name */
    char *name;       /* the device's part of the name, and room for DEVICE_PART_COUNT */
    uint32_t name_count;
    char *data; /* the rest of it */
    uint32_t data_count;
    /* If special names were allowed, whether it was one. If not, whether a device was given. */
    uint32_t flag;
};

result_t Device_Split(const char *s, uint32_t count, struct parts *parts, bool allow_special,
                      bool check_data, bool logical);

/* io_devices.c */
bool IO_FindDevice(const char *name, uint32_t count, address_t *before, address_t *found);
void IO_ForgetDevices(void);
void IO_RemoveOwnDevices(void);
result_t IO_DeviceGone(struct stream *stream, uint32_t function, uintptr_t argument);

/* io_environment.c */
extern address_t io_environment; /* the current one */
extern stream_t io_null_stream;
extern stream_t io_input, io_output, io_control, io_error;
result_t IO_NotOpen(struct stream *stream, uint32_t function, uintptr_t argument);
struct stream *IO_Stream(stream_t stream);
stream_t IO_StreamByNumber(uint32_t number);
stream_t IO_NewStream(void);
bool IO_IsInEnvironment(stream_t stream);
result_t IO_ReleaseStream(stream_t stream);
result_t IO_CallStream(stream_t stream, uint32_t function, uintptr_t argument);

/* The drivers: console_device.c, console_stream.c and null_device.c. The others are for tests only.
 */
result_t Console_Driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                        uint32_t data_count, void *parameter);
result_t Console_Stream(struct stream *stream, uint32_t function, uintptr_t argument);
result_t Console_RefuseRead(bool take);
result_t Console_RefuseWrite(uint8_t c);
result_t Console_ReadEnd(bool take);
result_t Null_Driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                     uint32_t data_count, void *parameter);
result_t Null_Stream(struct stream *stream, uint32_t function, uintptr_t argument);

#endif
