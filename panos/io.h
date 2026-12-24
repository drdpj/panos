/* IO: streams of bytes to and from devices.

   A stream is opened with a name such as "kb:" or "adfs:report": the device, a colon, and data
   for the device. The number of a stream is the address of its record in the heap.

   Four streams are remembered: the selected input and output, which most programs use, and the
   control and error streams. Their names are "input:", "output:", "control:" and "error:". */
#ifndef IO_H
#define IO_H

#include "panos.h"

typedef address_t stream_t;

/* What a device or a stream can do. The names of the flags are ours. */
enum {
    TYPE_FILE = 0x21, /* the bit for the null device is in it too */
    TYPE_KEYBOARD = 0x02,
    TYPE_INPUT = 0x04,
    TYPE_OUTPUT = 0x08,
    TYPE_UPDATE = 0x10,
    TYPE_NULL = 0x20,
    TYPE_LINES = 0x40, /* it works on whole lines, and shows control characters as text */
};

/* The size of the screen is 0 where there is none. DeviceType gives the numbers of columns and
   rows. StreamType gives the last column and row, which are one less. */
struct device_type {
    uint32_t flags;
    uint32_t columns;
    uint32_t rows;
    uint32_t unknown; /* always 15 for the devices that are converted */
    uint32_t rest[6]; /* for files */
};

/* A driver does one of these functions for a device. device.h explains them. */
typedef result_t (*driver_t)(uint32_t function, const char *name, uint32_t name_count,
                             const char *data, uint32_t data_count, void *parameter);

/* Devices. (io_devices.c) */
result_t IO_AddDevice(const char *name, uint32_t count, driver_t driver);
result_t IO_RemoveDevice(const char *name, uint32_t count);
result_t IO_DeviceType(struct device_type *type, const char *name, uint32_t count);
result_t IO_FullDeviceType(struct device_type *type, const char *name, uint32_t count);
result_t IO_SetTabs(const char *stops, uint32_t count);
result_t IO_GetTabs(char *stops, uint32_t count, uint32_t *length);

/* Opening, closing and selecting streams. (io.c) */
result_t IO_FindInput(const char *name, uint32_t count);
result_t IO_FindOutput(const char *name, uint32_t count);
result_t IO_FindUpdate(const char *name, uint32_t count);
result_t IO_CloseStream(stream_t stream);
result_t IO_SelectInput(stream_t stream);
result_t IO_SelectOutput(stream_t stream);
result_t IO_SelectUpdate(stream_t stream);
result_t IO_SetControlStream(stream_t stream);
result_t IO_SetErrorStream(stream_t stream);
result_t IO_InputStream(void);
result_t IO_OutputStream(void);
result_t IO_ControlStream(void);
result_t IO_ErrorStream(void);

/* Reading and writing. Those with an S are for any stream, and the others for the selected one.
   (io_transfer.c) */
result_t IO_ReadByte(void);
result_t IO_CurrentByte(void);
result_t IO_WriteByte(uint32_t byte);
result_t IO_BlockRead(uint32_t *done, uint32_t length, void *buffer);
result_t IO_BlockWrite(uint32_t *done, uint32_t length, const void *buffer);
result_t IO_FlushOutput(void);
result_t IO_SReadByte(stream_t stream);
result_t IO_SCurrentByte(stream_t stream);
result_t IO_SWriteByte(stream_t stream, uint32_t byte);
result_t IO_SBlockRead(uint32_t *done, stream_t stream, uint32_t length, void *buffer);
result_t IO_SBlockWrite(uint32_t *done, stream_t stream, uint32_t length, const void *buffer);
result_t IO_SFlushOutput(stream_t stream);
result_t IO_GetFileOffset(uint32_t *offset, stream_t stream);
result_t IO_SetFileOffset(stream_t stream, uint32_t offset);
result_t IO_BytesOutstanding(uint32_t *available, stream_t stream);
result_t IO_EndOfFile(stream_t stream);
result_t IO_StreamType(struct device_type *type, stream_t stream);
result_t IO_FullStreamType(struct device_type *type, stream_t stream);

/* The same, but an error is signalled and not returned. (io_signal.c) */
void IO_XAddDevice(const char *name, uint32_t count, driver_t driver);
void IO_XRemoveDevice(const char *name, uint32_t count);
void IO_XDeviceType(struct device_type *type, const char *name, uint32_t count);
void IO_XFullDeviceType(struct device_type *type, const char *name, uint32_t count);
void IO_XSetTabs(const char *stops, uint32_t count);
uint32_t IO_XGetTabs(char *stops, uint32_t count);
stream_t IO_XFindInput(const char *name, uint32_t count);
stream_t IO_XFindOutput(const char *name, uint32_t count);
stream_t IO_XFindUpdate(const char *name, uint32_t count);
void IO_XCloseStream(stream_t stream);
void IO_XSelectInput(stream_t stream);
void IO_XSelectOutput(stream_t stream);
void IO_XSelectUpdate(stream_t stream);
void IO_XSetControlStream(stream_t stream);
void IO_XSetErrorStream(stream_t stream);
stream_t IO_XInputStream(void);
stream_t IO_XOutputStream(void);
stream_t IO_XControlStream(void);
stream_t IO_XErrorStream(void);
uint32_t IO_XReadByte(void);
uint32_t IO_XCurrentByte(void);
void IO_XWriteByte(uint32_t byte);
uint32_t IO_XBlockRead(uint32_t length, void *buffer);
void IO_XBlockWrite(uint32_t length, const void *buffer);
void IO_XFlushOutput(void);
uint32_t IO_XSReadByte(stream_t stream);
uint32_t IO_XSCurrentByte(stream_t stream);
void IO_XSWriteByte(stream_t stream, uint32_t byte);
uint32_t IO_XSBlockRead(stream_t stream, uint32_t length, void *buffer);
void IO_XSBlockWrite(stream_t stream, uint32_t length, const void *buffer);
void IO_XSFlushOutput(stream_t stream);
uint32_t IO_XGetFileOffset(stream_t stream);
void IO_XSetFileOffset(stream_t stream, uint32_t offset);
uint32_t IO_XBytesOutstanding(stream_t stream);
bool IO_XEndOfFile(stream_t stream);
void IO_XStreamType(struct device_type *type, stream_t stream);
void IO_XFullStreamType(struct device_type *type, stream_t stream);

/* For Panos itself. The names are those of 0.12, but RemoveAllDevices is ours.
   (io_environment.c, io_devices.c) */
void IO_Initialise(void);
result_t IO_PushEnvironment(void);
void IO_PopEnvironment(void);
void IO_RemoveAllDevices(void);

#endif
