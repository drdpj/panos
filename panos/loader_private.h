/* What the files of Loader share. The names are ours. */
#ifndef LOADER_PRIVATE_H
#define LOADER_PRIVATE_H

#include "loader.h"
#include "program_private.h"
#include "programs.h"

/* The errors of Loader, which have FACILITY_LOADER. */
enum {
    LOADER_BAD_IMAGE = 0,
    LOADER_NO_MODULE = 1,
    LOADER_NO_PROCEDURE = 2,
    LOADER_NO_DATA = 3,
    LOADER_BAD_NAME = 4,
    LOADER_NOT_A_FILE = 5,
    LOADER_IS_SYSTEM = 6, /* the image is Panos or something like it, */
    LOADER_IS_DRIVER = 7, /* or a device's driver */
};

#define LOADER_ERROR(code) PANOS_ERROR(FACILITY_LOADER, code)

enum {
    LONGEST_NAME = 255, /* as its length is in a byte */
};

/* A name, as an image has it. */
struct loader_name {
    uint8_t length;
    char text[LONGEST_NAME];
};

/* An entry in the table that the 32016 has for a program's modules. The number of a module is the
   address of its entry, and an entry must be in the first 64 KB. The 32016 ignores "next". */
struct module_entry {
    struct module module;
    address_t next;
};

/* A program that is loaded. This stays in the heap until it ends. */
struct loaded_program {
    address_t modules; /* the first struct module_entry */
    uint32_t module_count;
    uint32_t has_own_block; /* the uninitialised section is in a block of its own */
    uint32_t in_store;      /* the code is still in a file of the device "store:" */
    struct program_section sections[SECTION_COUNT];
    address_t stack;
    address_t entry;
    address_t outer; /* the program that runs this one, or NIL */
};

/* The start of the file of an image. Then come:
     - how each word of the module table is relocated, in 4 bits for each
     - the same for each word of the link tables
     - the places of the other words that are relocated, one list for each way of doing it
     - the names
     - the module table, with four words for each module
     - the sections. The link tables are at the end of the read-only one. */
struct image_header {
    uint32_t magic;
    uint32_t entry;
    uint32_t module_count;
    uint32_t link_count;
    uint32_t place_counts[7]; /* for RELOCATE_MODULE to RELOCATE_DATA */
    uint32_t names_size;
    uint32_t pure_size;
    uint32_t read_only_size; /* without the link tables */
    uint32_t writeable_size;
    uint32_t uninitialised_size;
    uint32_t kind; /* one of those below */
    uint32_t unused[15];
};

/* What an image is for. */
enum {
    IMAGE_PROGRAM = 0,
    IMAGE_WITHOUT_ESCAPE = 1, /* the same, but the Escape key doesn't end it */
    IMAGE_DRIVER = 2,
    IMAGE_SYSTEM = 3,
};

/* How a word is relocated. */
enum {
    RELOCATE_NOTHING = 0,
    RELOCATE_MODULE = 1,        /* its lower half is the number of a module */
    RELOCATE_PURE = 2,          /* it is a place in this section, or in the three after it */
    RELOCATE_UNINITIALISED = 5, /* the last of those */
    RELOCATE_PROCEDURE = 6,     /* it says where two names are: a procedure's and its module's */
    RELOCATE_DATA = 7,          /* the same, but it needn't be a procedure */
};

/* An image that has been loaded, and is being linked. */
struct image {
    address_t address; /* of the file */
    uint32_t length;
    bool in_store; /* it is a file of the device "store:", so its code is used where it is */

    /* Where things are in the file, from its start. */
    uint32_t links_how; /* how the link tables are relocated */
    uint32_t places;
    uint32_t names;
    uint32_t modules;
    uint32_t sections_at;

    struct program_section sections[SECTION_COUNT]; /* where they will be */
    bool has_own_block; /* the uninitialised section is in a block of its own */
};

/* loader.c */
extern address_t loader_program; /* the newest struct loaded_program, or NIL */
struct loaded_program *loader_current(void);

/* loader_declare.c */
extern address_t loader_program_modules; /* the first module that programs have named, or NIL */
void loader_forget_names(address_t program);

/* loader_find.c */
struct loader_module *loader_find_module(address_t list, const struct loader_name *name);
bool loader_make_name(struct loader_name *name, const char *text, uint32_t count);
result_t loader_find_procedure(address_t *procedure, const struct loader_name *module,
                               const struct loader_name *name);
result_t loader_find_data(uint32_t *value, const struct loader_name *module,
                          const struct loader_name *name);

/* loader_run.c */
result_t loader_call_handlers(struct loaded_program *program, uint32_t request);

/* loader_image.c */
result_t loader_prepare(struct image *image, address_t *entry, uint32_t *kind);

/* loader_relocate.c */
result_t loader_relocate(const struct image *image, address_t *entry);
void loader_copy_words(address_t from, address_t to, uint32_t size);

#endif
