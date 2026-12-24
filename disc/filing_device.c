/* The devices "adfs:" and "host:", and the discs that each has. */
#include "filing_device.h"

static struct filing_device adfs = {.extension_directories = true, .directory = "$"};
static struct filing_device host = {.extension_directories = false, .directory = "$"};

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

/* Tells IO about the devices that have a disc. The root of the first disc becomes the working
   directory. Call this after the discs have been added. */
result_t filing_device_start(void)
{
    result_t result = 0;

    if (host.drive_count != 0) {
        result = IO_AddDevice("host", 4, host_driver);
    }
    if (result >= 0 && adfs.drive_count != 0) {
        result = IO_AddDevice("adfs", 4, adfs_driver);
    }
    if (result >= 0 && host.drive_count + adfs.drive_count != 0) {
        /* Panos looks for this one when a name has no device, and then uses the default. */
        result = IO_AddDevice("", 1, adfs_driver);
    }
    if (result >= 0 && host.drive_count + adfs.drive_count != 0) {
        result = File_SetWorkingDirectory(adfs.drive_count != 0 ? "adfs:$" : "host:$", 6);
    }
    return result;
}
