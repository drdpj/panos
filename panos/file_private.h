/* What the files of File share. The names are ours. */
#ifndef FILE_PRIVATE_H
#define FILE_PRIVATE_H

#include "device.h"
#include "file.h"

/* The sizes of arrays for names, and of the parts of a pattern. */
enum {
    FILE_NAME_COUNT = 15, /* one part of a name, with its extension */
    PATTERN_DEVICE_COUNT = 30,
    PATH_COUNT = 134,
    FULL_NAME_COUNT = 164,
    EXTENSION_COUNT = 5,
};

/* The errors that are used here. */
enum {
    FILE_OTHER_DEVICE = 4,
    FILE_BAD_HANDLE = 5,
    FILE_BAD_INDEX = 7,
    FILE_NO_DIRECTORY = 9,
    FILE_ILLEGAL_NAME = 11,
    FILE_TWO_WILD_PATHS = 15,
    FILE_DIFFERENT_WILD = 16,
    FILE_NO_WILD_MATCH = 17,
    FILE_EMPTY_PART = 41,
};

/* A directory that has been read. Its address is the handle. */
struct directory {
    uint32_t magic;
    uint32_t with_information;
    address_t files; /* an array of addresses, of struct found_file */
    uint32_t count;
};

enum {
    MAGIC_OPEN_DIRECTORY = 0x01234567,
    MAGIC_CLOSED_DIRECTORY = 0x76543210,
};

/* A file that has been found. If information isn't wanted, there is only the name. */
struct found_file {
    address_t name; /* a string */
    uint32_t kind;
    struct file_information file;
    struct time_stamp date;
};

/* What "..." means for the rest of a pattern. */
enum any_depth {
    THIS_DIRECTORY, /* there was none */
    ANY_DIRECTORY,  /* the pattern is to be looked for here, and in every directory inside */
    EVERYTHING,     /* there is no more pattern, so every file is wanted */
};

/* In all of these, "logical" is false for a name that is as the disc has it. */

/* file_driver.c */
result_t File_Error(uint32_t code);
result_t File_NameError(uint32_t code, const char *name, uint32_t count);
result_t File_CallDevice(address_t *device, uint32_t function, const char *name, uint32_t count,
                         void *parameter, bool logical);
result_t File_CallDriver(uint32_t function, const char *name, uint32_t count, void *parameter,
                         bool logical);

/* file.c */
result_t File_Information(struct file_information *information, struct time_stamp *date,
                          const char *name, uint32_t count, bool logical);
uint32_t File_Kind(const char *name, uint32_t count);

/* file_name.c */
void File_Join(const char *a, uint32_t a_count, const char *b, uint32_t b_count, char *to,
               uint32_t to_count);
result_t File_FullName(char *device, uint32_t device_count, uint32_t *device_length, char *path,
                       uint32_t path_count, uint32_t *path_length, const char *name, uint32_t count,
                       bool logical);

/* file_pattern.c */
result_t File_SplitPattern(const char *name, uint32_t count, char *device, char *pattern);
result_t File_CountDots(const char *device, const char *pattern);
bool File_TakePlainParts(char *directory, enum any_depth *depth, char *pattern);
bool File_DividePattern(const char *pattern, char *first, char *rest);

/* file_physical.c */
result_t File_VisitPhysical(const char *name, uint32_t count, file_information_visitor_t visitor,
                            uintptr_t argument);

/* file_search.c */
result_t File_ReadDirectory(address_t *handle, const char *name, uint32_t count,
                            uint32_t with_information, uint32_t without_extensions,
                            const char *filter, uint32_t filter_count, bool logical);
void File_DisposeFound(address_t *address);

#endif
