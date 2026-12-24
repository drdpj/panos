/* File: its errors, and calling the driver of a device. From Panos 1.40, module 21 (047C4 to
 * 04AF2). */
#include "file_private.h"

/* ---- Errors ---- */

/* Acorn: 047C4 */
result_t File_Error(uint32_t code)
{
    return Error_WithText(FACILITY_FILE, code, "", 1);
}

/* Acorn: 047DA */
result_t File_NameError(uint32_t code, const char *name, uint32_t count)
{
    return Error_WithText(FACILITY_FILE, code, name, count);
}

/* ---- Calling a driver ---- */

/* Takes a name apart, and calls the driver of its device. Sets *device. Acorn: 049EA */
result_t File_CallDevice(address_t *device, uint32_t function, const char *name, uint32_t count,
                         void *parameter, bool logical)
{
    char device_name[DEVICE_PART_COUNT];
    char data[DATA_PART_COUNT];
    struct parts parts = {
        .name = device_name,
        .name_count = sizeof device_name,
        .data = data,
        .data_count = sizeof data,
    };
    result_t result = Device_Split(name, count, &parts, false, true, logical);

    if (result < 0) {
        return result;
    }
    *device = parts.device;
    const struct device *found = AT(parts.device);
    return PROCEDURE_AT(driver_t, found->driver)(function, device_name, sizeof device_name, data,
                                                 sizeof data, parameter);
}

/* Acorn: 04A4B */
result_t File_CallDriver(uint32_t function, const char *name, uint32_t count, void *parameter,
                         bool logical)
{
    address_t device;

    return File_CallDevice(&device, function, name, count, parameter, logical);
}

/* Logs on or off. The driver is given the user's name in place of the file's. Acorn: 04A66 */
static result_t call_for_user(uint32_t function, const char *device, uint32_t count,
                              const char *user, uint32_t user_count)
{
    char device_name[DEVICE_PART_COUNT];
    char data[DATA_PART_COUNT];
    struct parts parts = {
        .name = device_name,
        .name_count = sizeof device_name,
        .data = data,
        .data_count = sizeof data,
    };
    result_t result = Device_Split(device, count, &parts, false, false, false);

    if (result < 0) {
        return result;
    }
    const struct device *found = AT(parts.device);
    return PROCEDURE_AT(driver_t, found->driver)(function, device_name, sizeof device_name, user,
                                                 user_count, 0);
}

/* Acorn: 04AC1 */
result_t File_Logon(const char *device, uint32_t count, const char *user, uint32_t user_count)
{
    return call_for_user(DRIVER_LOG_ON, device, count, user, user_count);
}

/* Acorn: 04ADA */
result_t File_Logoff(const char *device, uint32_t count, const char *user, uint32_t user_count)
{
    return call_for_user(DRIVER_LOG_OFF, device, count, user, user_count);
}
