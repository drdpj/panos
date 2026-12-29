/* The devices "adfs:" and "host:", which connect Panos's File to the filing systems here. This
   takes the place of Acorn's module 24, Filing, which called the BBC Micro's filing systems.

   A name is a device, perhaps a drive, and a path: "adfs::1.$.Src.Hello-mod". The first drive is 0.
   Without a drive or '$', the path begins at the device's current directory.

   "adfs:" has the ADFS discs. Its files with extensions are kept as Acorn's Panos kept them, with
   "Hello-mod" as "Hello" in a directory "_mod".

   "host:" has the FAT discs, as that is how a folder of the computer outside looks to a virtual
   machine. There "Hello-mod" is "Hello.mod". A dot in any other place is shown as '/'. Panos can't
   use every name that FAT can have: they can be too long, or have spaces in them. Such a file is
   shown by a name made from its short one, such as "LONGNA!1-txt". */
#ifndef FILING_DEVICE_H
#define FILING_DEVICE_H

#include "../panos/device.h"
#include "../panos/file.h"
#include "filing.h"

enum {
    FILING_MOST_DRIVES = 4,
    FILING_PATH_SIZE = 256,  /* a path with the names that Panos uses */
    FILING_REAL_SIZE = 1024, /* a path with the names on the disc */
    FILING_NAME_COUNT = 15,  /* the longest name that Panos can show */
};

struct filing_device {
    bool extension_directories; /* true for ADFS */
    struct volume *drives[FILING_MOST_DRIVES];
    uint32_t drive_count;
    uint32_t drive; /* the current one */
    char directory[FILING_PATH_SIZE];
};

/* Where a name leads. */
struct filing_place {
    struct volume *volume;
    uint32_t drive;
    char path[FILING_PATH_SIZE]; /* from "$" */
    char real[FILING_REAL_SIZE]; /* the same, with the names that are on the disc */
};

/* filing_device.c */
void filing_device_add_adfs(struct volume *volume);
void filing_device_add_host(struct volume *volume);
/* Another system can have discs of its own kind. They are the drives of a device with this name,
   whose files look as those of "host:" do. The device is there even if no disc is. If it is used
   then, "look" is called first, and may find a new one. */
void filing_device_name_own(const char *name, void (*look)(void));
void filing_device_add_own(struct volume *volume);
result_t filing_device_start(void);

/* filing_place.c */
result_t filing_place_find(const struct filing_device *device, const char *data, uint32_t count,
                           struct filing_place *place);
void filing_place_parent(const char *path, char *parent);

/* filing_name.c */
void filing_name_show(const struct filing_device *device, const struct file *file, char *shown);
bool filing_name_matches(const struct filing_device *device, const struct file *file,
                         const char *name, uint32_t length);
bool filing_name_map(const struct filing_device *device, char *path, uint32_t size);

/* filing_driver.c */
result_t filing_driver(struct filing_device *device, uint32_t function, const char *data,
                       uint32_t data_count, void *parameter);

/* filing_file.c: what the driver does with whole files */
result_t filing_error(result_t error, const char *name, uint32_t count);
result_t filing_get_information(const struct filing_place *place,
                                struct driver_information *information);
result_t filing_set_information(const struct filing_place *place,
                                const struct driver_information *information);
result_t filing_list(const struct filing_device *device, const struct filing_place *place,
                     address_t *list);
result_t filing_load(const struct filing_place *place, const struct driver_block *block);
result_t filing_save(const struct filing_device *device, const struct filing_place *place,
                     const struct driver_block *block);
result_t filing_create(const struct filing_device *device, const struct filing_place *place,
                       uint32_t length);
result_t filing_delete(const struct filing_device *device, const struct filing_place *place);
result_t filing_rename(const struct filing_device *device, const struct filing_place *from,
                       const struct filing_place *to);

#endif
