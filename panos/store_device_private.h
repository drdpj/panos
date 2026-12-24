/* What the parts of the device "store:" share. */
#ifndef STORE_DEVICE_PRIVATE_H
#define STORE_DEVICE_PRIVATE_H

#include "device.h"
#include "file.h"
#include "machine.h"
#include "store_device.h"

/* The errors of File that this device uses. */
enum {
    STORE_NOT_FOUND = 3,
    STORE_NO_ROOM = 6,
    STORE_BAD_DEVICE = 8,
    STORE_NO_DIRECTORY = 9,
    STORE_ILLEGAL_NAME = 11,
    STORE_NO_NAME = 12,
    STORE_EXISTS = 14,
    STORE_TOO_LARGE = 18,
    STORE_LONG_NAME = 19,
    STORE_DIRECTORY_EXISTS = 20,
    STORE_NOT_A_DIRECTORY = 21,
    STORE_IN_USE = 22,
    STORE_TOO_MANY_OPEN = 23,
    STORE_LOCKED = 24,
    STORE_CANT_READ = 25,
    STORE_CANT_WRITE = 26,
    STORE_OBJECT_NOT_FOUND = 27,
    STORE_NOT_EMPTY = 28,
    STORE_NOT_A_FILE = 29,
    STORE_CURRENT_RENAMED = 37,
    STORE_CURRENT_DELETED = 38,
    STORE_IN_PIECES = 39,
};

enum {
    STORE_NAME_SIZE = 16, /* a name of 15 characters, and a zero byte */
    STORE_PATH_SIZE = 124,
    STORE_MOST_OPEN = 10,
};

/* The attributes of a file. For programs, the bit for NOT_LOCKED is the other way round. */
enum {
    STORE_CAN_READ = 1 << 0,
    STORE_CAN_WRITE = 1 << 1,
    STORE_NOT_LOCKED = 1 << 3,
    STORE_IS_ROOT = 1 << 9,
};

/* The magic number of a directory that is in use. */
enum {
    STORE_DIRECTORY_USED = 0x52434C53,
};

/* A piece of a file. This is at the start of a block of the heap, and what is in the piece comes
   after it. */
struct extent {
    address_t data;
    uint32_t high; /* the offset of its last byte */
    uint32_t unused;
    address_t next; /* or NIL */
};

/* A file or a directory. */
struct store_file {
    uint32_t magic; /* only a directory has it */
    char name[STORE_NAME_SIZE];
    address_t next; /* in the same directory. The last is followed by the root */
    address_t
        contents; /* the first file in a directory, or the root if it is empty. NIL for a file */
    struct time_stamp date;
    address_t load;
    address_t execute;
    uint32_t attributes;
    uint32_t length;
    address_t data; /* the first extent, or NIL */
};

/* A file that is open. Those who have it know it by its number, from 1. */
struct open_store_file {
    bool in_use;
    uint32_t mode;
    address_t file;
    uint32_t offset; /* of the next byte */
    uint32_t length;
};

/* What is where. */
struct store_device {
    address_t sections; /* the room for directories, or NIL */
    address_t root;
    address_t current; /* the current directory */
    char current_path[STORE_PATH_SIZE];
    char last_path[STORE_PATH_SIZE]; /* what the driver was last asked about */
    struct open_store_file open[STORE_MOST_OPEN];
};

extern struct store_device store_device;

/* The size of an extent for a file whose length isn't known, with what is at its start. The tests
   make it smaller, as they have little memory. */
extern int32_t store_device_extent_size;

static inline struct store_file *StoreDevice_File(address_t file)
{
    return AT(file);
}

/* ---- store_device.c: what files are made of ---- */

result_t StoreDevice_Error(uint32_t code);
result_t StoreDevice_NameError(uint32_t code, const char *name, uint32_t count);
address_t StoreDevice_NewDirectory(void);
void StoreDevice_FreeDirectory(address_t directory);
result_t StoreDevice_NewExtent(address_t *extent, int32_t size);
void StoreDevice_FreeExtents(address_t *extent);
result_t StoreDevice_FindOffset(address_t file, uint32_t offset, address_t *extent, bool extend);

/* ---- store_device_path.c: finding files ---- */

result_t StoreDevice_WholePath(const char *data, uint32_t count, char *path);
bool StoreDevice_HasCurrent(const char *path);
uint32_t StoreDevice_FindIn(address_t *file, const char *name, uint32_t count);
result_t StoreDevice_FindDirectory(address_t *directory, char *path, uint32_t count);
result_t StoreDevice_Find(address_t *directory, address_t *file, const char *path, uint32_t count);
result_t StoreDevice_CheckAttributes(address_t file, uint32_t wanted);

/* ---- store_device_change.c: making, deleting and renaming ---- */

result_t StoreDevice_Create(address_t directory, const char *name, uint32_t count, int32_t size);
result_t StoreDevice_CreateDirectory(const char *path);
result_t StoreDevice_Delete(address_t directory, const char *name, uint32_t count);
result_t StoreDevice_Rename(const char *path, const struct driver_text *new_name);

/* ---- store_device_open.c: files that are open ---- */

result_t StoreDevice_Use(address_t file);
result_t StoreDevice_Open(uint32_t mode, int32_t size, const char *path);
void StoreDevice_Close(struct open_store_file *open);
struct open_store_file *StoreDevice_OpenFile(uint32_t number);

/* store_device_stream.c */
result_t StoreDevice_Stream(struct stream *stream, uint32_t function, uintptr_t argument);

/* store_device_information.c */
result_t StoreDevice_GetInformation(const char *path, struct driver_information *information);
result_t StoreDevice_SetInformation(const char *path, const struct driver_information *information);
result_t StoreDevice_List(const char *path, address_t *files);

/* store_device_driver.c */
result_t StoreDevice_Driver(uint32_t function, const char *name, uint32_t name_count,
                            const char *data, uint32_t data_count, void *parameter);

#endif
