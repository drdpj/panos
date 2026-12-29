/* The devices "adfs:" and "host:", and perhaps another, and the discs that each has. */
#include "filing_device.h"

static struct filing_device adfs = {.extension_directories = true, .directory = "$"};
static struct filing_device host = {.extension_directories = false, .directory = "$"};

static struct filing_device own = {.extension_directories = false, .directory = "$"};
static const char *own_name; /* or null if there is no such device */
static void (*own_look)(void);

static void add_drive(struct filing_device *device, struct volume *volume)
{
    if (device->drive_count < FILING_MOST_DRIVES) {
        device->drives[device->drive_count] = volume;
        device->drive_count++;
    }
}

void filing_device_add_adfs(struct volume *volume)
{
    add_drive(&adfs, volume);
}

void filing_device_add_host(struct volume *volume)
{
    add_drive(&host, volume);
}

void filing_device_name_own(const char *name, void (*look)(void))
{
    own_name = name;
    own_look = look;
}

void filing_device_add_own(struct volume *volume)
{
    add_drive(&own, volume);
}

static result_t adfs_driver(uint32_t function, const char *name, uint32_t name_count,
                            const char *data, uint32_t data_count, void *parameter)
{
    (void)name;
    (void)name_count;
    return filing_driver(&adfs, function, data, data_count, parameter);
}

static result_t host_driver(uint32_t function, const char *name, uint32_t name_count,
                            const char *data, uint32_t data_count, void *parameter)
{
    (void)name;
    (void)name_count;
    return filing_driver(&host, function, data, data_count, parameter);
}

static result_t own_driver(uint32_t function, const char *name, uint32_t name_count,
                           const char *data, uint32_t data_count, void *parameter)
{
    (void)name;
    (void)name_count;
    if (own.drive_count == 0) {
        own_look();
    }
    return filing_driver(&own, function, data, data_count, parameter);
}

/* The root of the first disc. Those of Acorn's kind come first, as programs expect them. */
static result_t choose_directory(void)
{
    char name[FILING_NAME_COUNT + 3];
    const char *device = "host";

    if (adfs.drive_count != 0) {
        device = "adfs";
    } else if (own.drive_count != 0) {
        device = own_name;
    }
    String_ConcatCC(device, String_LengthS(device), ":$", 2, name, sizeof name);
    return File_SetWorkingDirectory(name, String_LengthC(name, sizeof name));
}

/* Tells IO about the devices that have a disc. The root of the first disc becomes the working
   directory. Call this after the discs have been added. */
result_t filing_device_start(void)
{
    const uint32_t count = host.drive_count + adfs.drive_count + own.drive_count;
    result_t result = 0;

    if (host.drive_count != 0) {
        result = IO_AddDevice("host", 4, host_driver);
    }
    if (result >= 0 && adfs.drive_count != 0) {
        result = IO_AddDevice("adfs", 4, adfs_driver);
    }
    if (result >= 0 && own_name) {
        result = IO_AddDevice(own_name, String_LengthS(own_name), own_driver);
    }
    if (result >= 0 && count != 0) {
        /* Panos looks for this one when a name has no device, and then uses the default. */
        result = IO_AddDevice("", 1, adfs_driver);
    }
    return result >= 0 && count != 0 ? choose_directory() : result;
}
