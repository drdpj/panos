/* Filing systems. This is not part of Acorn's Panos, which left files to the BBC Micro.

   A volume is a disc, or anything else that has files, such as a folder of the computer that Panos
   runs on. Each kind of filing system gives the same set of procedures. So the rest of the system
   doesn't need to know which kind a file is on. ADFS is the first of them.

   A path begins with "$", the root. The parts have dots between them: "$.Library.Set". */
#ifndef FILING_H
#define FILING_H

#include "../panos/panos.h"

/* Errors have the BBC Micro's numbers, which Panos knows what to do with. A procedure that fails
   returns the number with a minus sign. */
enum {
    FILING_MAP_FULL = 0x99, /* the list of free space has too many pieces */
    FILING_BROKEN_DIRECTORY = 0xA8,
    FILING_BAD_MAP = 0xA9,
    FILING_BAD_RENAME = 0xB0, /* a directory can't go inside itself */
    FILING_DIRECTORY_FULL = 0xB3,
    FILING_DIRECTORY_NOT_EMPTY = 0xB4,
    FILING_OUTSIDE_FILE = 0xB7,
    FILING_IN_USE = 0xC2, /* another machine, or another program, has it open */
    FILING_LOCKED = 0xC3,
    FILING_ALREADY_EXISTS = 0xC4,
    FILING_DISC_FULL = 0xC6,
    FILING_DISC_ERROR = 0xC7,
    FILING_BAD_NAME = 0xCC,
    FILING_NOT_FOUND = 0xD6,
};

/* What can be done with a file. */
enum {
    FILE_READ = 1,
    FILE_WRITE = 2,
    FILE_LOCKED = 4, /* it can't be replaced, renamed or deleted */
    FILE_EXECUTE = 8,
};

enum {
    LONGEST_FILE_NAME = 255, /* of any filing system. ADFS allows 10 characters */
    LONGEST_SHORT_NAME = 12,
};

struct file {
    char name[LONGEST_FILE_NAME + 1];        /* without its directory */
    char short_name[LONGEST_SHORT_NAME + 1]; /* another name for the same file, or the same name */
    uint32_t load;
    uint32_t execute; /* these two can hold the date instead */
    uint32_t length;
    uint32_t attributes;
    bool is_directory;
};

struct volume;

/* What a filing system does. They all return 0, unless they say something else. */
struct filing_system {
    /* Finds out about a file or directory. */
    result_t (*find)(struct volume *volume, const char *path, struct file *file);
    /* Finds out about one file in a directory. "index" starts at 0. Returns 1, or 0 if there are no
       more. */
    result_t (*list)(struct volume *volume, const char *path, uint32_t index, struct file *file);
    /* Reads a part of a file. */
    result_t (*read)(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                     void *to);
    /* Writes a whole file, in place of any that has this path. "file" gives everything but the
       name. */
    result_t (*save)(struct volume *volume, const char *path, const struct file *file,
                     const void *data);
    /* Writes a part of a file. This can go past the end, and then the file gets longer. But it
       can't begin after the end. */
    result_t (*write)(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                      const void *data);
    /* Changes the addresses and attributes. */
    result_t (*set)(struct volume *volume, const char *path, const struct file *file);
    /* Deletes a file, or a directory that is empty. */
    result_t (*remove)(struct volume *volume, const char *path);
    /* Gives a file or directory a new path, which may be in another directory. */
    result_t (*rename)(struct volume *volume, const char *from, const char *to);
    result_t (*make_directory)(struct volume *volume, const char *path);
    /* Says that a file is open now, or that it has been closed. These are null if nobody else can
       change the disc. */
    result_t (*open)(struct volume *volume, const char *path, bool writes);
    void (*close)(struct volume *volume, const char *path, bool writes);
};

struct volume {
    const struct filing_system *system;
};

/* Something that holds sectors of 256 bytes, as Acorn's discs do. */
enum {
    SECTOR_SIZE = 256,
};

struct block_device {
    uint32_t sector_count;
    /* They return false if the disc fails. */
    bool (*read)(struct block_device *device, uint32_t sector, uint32_t count, void *to);
    bool (*write)(struct block_device *device, uint32_t sector, uint32_t count, const void *from);
};

/* filing_error.c */
const char *filing_error_text(uint32_t number);

/* bytes.c: things that every filing system needs */
uint32_t bytes_get(const uint8_t *from, int count);
void bytes_put(uint8_t *to, int count, uint32_t value);
void bytes_copy(uint8_t *to, const uint8_t *from, uint32_t count);
void bytes_clear(uint8_t *to, uint32_t count);
char bytes_capital(char c);
bool bytes_read(struct block_device *device, uint32_t sector, uint32_t from, uint32_t length,
                uint8_t *to);
bool bytes_write(struct block_device *device, uint32_t sector, uint32_t from, uint32_t length,
                 const uint8_t *data);

#endif
