/* IO: the list of devices. From Panos 1.40, module 34 (0DD92, 0DED8 to 0E088, and 0E4F3 to 0E5B2).

   The newest device is first, so a program can add one with the same name as a device of the
   program that called it. */
#include "device.h"

static address_t first_device = NIL;

static struct device *device_at(address_t device)
{
    return AT(device);
}

/* Empties the list, for the start. */
void IO_ForgetDevices(void)
{
    first_device = NIL;
}

/* Finds a device, in which small letters count as capitals. Sets *found to it, and *before to the
   one before it in the list. Either can be NIL. The name is ours. Acorn: 0DED8 */
bool IO_FindDevice(const char *name, uint32_t count, address_t *before, address_t *found)
{
    address_t device = first_device;

    *before = NIL;
    while (device != NIL &&
           !String_EqualNoCaseCC(device_at(device)->name, DEVICE_NAME_SIZE, name, count)) {
        *before = device;
        device = device_at(device)->next;
    }
    *found = device;
    return device != NIL;
}

/* Finds a device that was added in the current environment. */
static bool find_own_device(const char *name, uint32_t count, address_t *before, address_t *found)
{
    return IO_FindDevice(name, count, before, found) &&
           device_at(*found)->environment == io_environment;
}

/* Tells a driver that its device has been added or removed. */
static result_t tell_driver(address_t driver, uint32_t function, const char *name, uint32_t count)
{
    return PROCEDURE_AT(driver_t, driver)(function, name, count, "", 1, 0);
}

/* ---- Adding and removing ---- */

/* Acorn: 0DF20 */
result_t IO_AddDevice(const char *name, uint32_t count, driver_t driver)
{
    address_t before;
    address_t address;

    if (String_LengthC(name, count) > DEVICE_NAME_SIZE) {
        return Device_ErrorWithText(IO_BAD_DEVICE, name, count);
    }
    if (find_own_device(name, count, &before, &address)) {
        return Device_ErrorWithText(IO_DEVICE_EXISTS, name, count);
    }
    Storage_Allocate(&address, sizeof(struct device));
    if (address == NIL) {
        return Device_Error(IO_NO_ROOM);
    }
    struct device *device = device_at(address);
    device->driver = ADDRESS_OF(driver);
    String_CopyCC(name, count, device->name, DEVICE_NAME_SIZE);
    device->environment = io_environment;
    device->next = NIL;

    result_t result = tell_driver(device->driver, DRIVER_ADDED, name, count);
    if (result < 0) {
        Storage_Deallocate(&address);
        return result;
    }
    device->next = first_device;
    first_device = address;
    return 0;
}

/* The procedure of a stream whose device has been removed.
   DIFFERENT: the stream has been closed, so its name is NIL. The original reads whatever is at
   that address. Nothing in Panos can reach this, as closed streams are refused first.
   Acorn: 0DFD1 */
result_t IO_DeviceGone(struct stream *stream, uint32_t function, uintptr_t argument)
{
    (void)function;
    (void)argument;
    if (stream->name == NIL) {
        return Device_Error(IO_DEVICE_GONE);
    }
    return Device_ErrorWithText(IO_DEVICE_GONE, AT(stream->name), 0x3FFFFFFF);
}

/* Closes the streams of the current environment that are open on a device. */
static void close_streams_on(address_t device)
{
    uint32_t number = 0;
    stream_t stream = IO_StreamByNumber(number);

    while (stream != NIL) {
        if (IO_Stream(stream)->device == device) {
            (void)IO_CloseStream(stream);
            IO_Stream(stream)->procedure = ADDRESS_OF(IO_DeviceGone);
        }
        number++;
        stream = IO_StreamByNumber(number);
    }
}

/* Removes a device of the current environment. The driver is told, but can't refuse.
   "name" can be the one in the device itself. Acorn: 0DFEA */
static result_t remove_device(const char *name, uint32_t count, bool close_streams)
{
    address_t before;
    address_t address;

    if (!find_own_device(name, count, &before, &address)) {
        return Device_ErrorWithText(IO_BAD_DEVICE, name, count);
    }
    if (close_streams) {
        close_streams_on(address);
    }
    const struct device *device = device_at(address);
    if (before == NIL) {
        first_device = device->next;
    } else {
        device_at(before)->next = device->next;
    }
    (void)tell_driver(device->driver, DRIVER_REMOVED, name, count);
    Storage_Deallocate(&address);
    return 0;
}

/* Acorn: 0E078 */
result_t IO_RemoveDevice(const char *name, uint32_t count)
{
    return remove_device(name, count, true);
}

/* Removes every device, when Panos ends. Acorn: 0DD92 */
void IO_RemoveAllDevices(void)
{
    while (first_device != NIL) {
        (void)remove_device(device_at(first_device)->name, DEVICE_NAME_SIZE, true);
    }
}

/* Removes the devices of the current environment. Its streams must be closed.
   Acorn: part of 0DD39 */
void IO_RemoveOwnDevices(void)
{
    address_t device = first_device;

    while (device != NIL) {
        address_t next = device_at(device)->next;

        if (device_at(device)->environment == io_environment) {
            (void)remove_device(device_at(device)->name, DEVICE_NAME_SIZE, false);
        }
        device = next;
    }
}

/* ---- Finding out about devices ---- */

/* Tells about a device, or about the stream if it is a special name.
   FAULT: for a special name only the first three words are set.
   DIFFERENT: the original leaves whatever was on the stack in the words that the driver doesn't
   set. Here they are 0. Acorn: 0E4F3 */
result_t IO_FullDeviceType(struct device_type *type, const char *name, uint32_t count)
{
    char device_part[DEVICE_PART_COUNT + 1];
    char data_part[DATA_PART_COUNT + 1];
    struct parts parts = {
        NIL, device_part, DEVICE_PART_COUNT, data_part, DATA_PART_COUNT, 0,
    };
    struct device_type found = {0};
    result_t result = Device_Split(name, count, &parts, true, true, true);

    if (result < 0) {
        return result;
    }
    if (parts.flag != 0) {
        return IO_StreamType(type, (stream_t)result);
    }
    result = PROCEDURE_AT(driver_t, device_at(parts.device)->driver)(
        DRIVER_TYPE, parts.name, parts.name_count, parts.data, parts.data_count, &found);
    if (result >= 0) {
        *type = found;
    }
    return result;
}

/* Sets only the first three words. Acorn: 0E57B */
result_t IO_DeviceType(struct device_type *type, const char *name, uint32_t count)
{
    struct device_type full;
    result_t result = IO_FullDeviceType(&full, name, count);

    if (result >= 0) {
        type->flags = full.flags;
        type->columns = full.columns;
        type->rows = full.rows;
    }
    return result;
}

/* ---- Tab stops ---- */

/* Acorn: 0E60A */
result_t IO_SetTabs(const char *stops, uint32_t count)
{
    return Device_SetTabs(stops, count);
}

/* Acorn: 0E619 */
result_t IO_GetTabs(char *stops, uint32_t count, uint32_t *length)
{
    Device_GetTabs(stops, count);
    *length = String_LengthC(stops, count);
    return 0;
}
