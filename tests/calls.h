/* The recorded calls of String, Store, Debug, Error, GlobalString and IO.

   A session is a list of calls that begins with P_START. Everything that the calls use is in one
   piece of memory, which has the same address for the C as it had in the 32016. After each call
   the whole of it must be the same as Acorn's code left it. */
#ifndef CALLS_H
#define CALLS_H

#include "../panos/decode_arg.h"
#include "../panos/device.h"
#include "../panos/file.h"
#include "../panos/file_stream.h"
#include "../panos/handler_private.h"
#include "../panos/machine.h"
#include "../panos/program.h"
#include "../panos/wild.h"
#include "tests.h"

/* Each list of names goes on from the one before it, so the order matters. */
#include "calls_names.h"

#include "error_names.h"

#include "time_names.h"

#include "io_names.h"

#include "file_names.h"

#include "stream_names.h"

#include "handler_names.h"

#include "decode_names.h"

#include "program_names.h"

#include "command_names.h"

#include "store_device_names.h"

#include "loader_names.h"

#include "port_names.h"

struct call {
    int procedure;
    uint32_t arguments[10];

    /* What Acorn's code did. */
    enum ending ending;
    uint32_t result; /* the result, or the error that was signalled */
    /* If it returned, Store_CurrentHeapEnd. If it signalled an error, how many words of arguments
       it gave with the error. */
    uint32_t extra;
    uint32_t crc;     /* of the memory. calls_memory.c explains it */
    const char *text; /* what it wrote. For P_POKE, the bytes to put in memory */
    uint32_t text_length;
};

struct call_set {
    const struct call *calls;
    uint32_t count;
    bool io;       /* the streams that IO remembers are in the CRC too */
    bool files;    /* File is Acorn's own, and not replaced by the script */
    bool commands; /* and so is Command */
    bool loader;   /* and so is Loader */
};

/* calls_run.c */
void calls_run(struct report *report, const struct call_set *calls);
/* store_device_tests.c */
void calls_run_with_store(struct report *report, const struct call_set *set);
/* Compares a character with what Acorn's code wrote. What the stand-ins for other modules are
   given is recorded as if it was written. */
void calls_write(uint8_t c);

/* calls_memory.c */
void calls_use_memory(bool use);
void calls_fill_memory(void);
void calls_poke(address_t address, const char *bytes, uint32_t count);
void calls_clear_free_blocks(void);
uint32_t calls_crc(bool with_io);

/* calls_stand_ins.c */
void calls_start_io(void);
void calls_set_keys(const char *keys, uint32_t count);
result_t calls_byte(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry);
result_t calls_check_name(const char *name, uint32_t count, bool logical);

/* calls_system.c */
void calls_start_system(void);
bool calls_set_system(const struct call *call);
uint32_t calls_last_error(char *text, uint32_t size);
void calls_read_clock(struct time_stamp *stamp);
void calls_set_clock(const struct time_stamp *stamp);
result_t calls_file_information(struct file_information *information, const char *name,
                                uint32_t count);
result_t calls_load_file(const char *name, uint32_t count, uint32_t length, address_t address);

/* calls_device.c: a device for the tests */
result_t calls_driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                      uint32_t data_count, void *parameter);
result_t calls_stream(struct stream *stream, uint32_t function, uintptr_t argument);

/* calls_tree.c: a device with files, for testing File */
void calls_forget_tree(void);
bool calls_set_tree(const struct call *call);
bool calls_has_tree(void);
result_t calls_tree_driver(uint32_t function, const char *name, uint32_t name_count,
                           const char *data, uint32_t data_count, void *parameter);

/* calls_tree_paths.c: the paths of that device */
enum {
    CALLS_LONGEST_PATH = 200,
};

uint32_t calls_last_part(const char *path);
void calls_whole_path(const char *name, const char *data, uint32_t data_count, char *path);

/* calls_open.c: the one file that streams can open. Its number is that of a file on the BBC Micro
 */
enum {
    CALLS_FILE = 0x502,
};

void calls_forget_open_file(void);
/* If the session has files with texts, makes this one the file that is open. Returns false if it
   isn't there. */
bool calls_choose_file(const char *path);
bool calls_set_open_file(const struct call *call);
result_t calls_read_file(uint32_t file, uint32_t offset, uint32_t length, void *to, uint32_t *done);
result_t calls_write_file(uint32_t file, uint32_t offset, uint32_t length, const void *from);
result_t calls_file_length(uint32_t file, uint32_t *length);
result_t calls_flush_file(uint32_t file);
result_t calls_close_file(uint32_t file);

/* calls_programs.c: programs with errors and events */
extern const struct program_runner calls_programs;
void calls_forget_programs(void);
bool calls_set_programs(const struct call *call);
void calls_for_each_module(void (*procedure)(uint32_t module, void *argument), void *argument);
/* In calls_run.c, as they end a call. */
void calls_resume(const struct environment *place);
void calls_end(result_t error);
result_t calls_run_protected(result_t (*procedure)(const void *argument), const void *argument);
void calls_leave(void);

/* calls_decode.c */
bool calls_set_decode(const struct call *call);

/* calls_program.c: programs that do nothing */
struct program_request;
bool calls_set_program(const struct call *call);
result_t calls_run_image(result_t *ended, const struct program_request *request);
result_t calls_obey_file(result_t *ended, const struct program_request *request);
result_t calls_push_loader(void);
void calls_pop_loader(void);

/* calls_command.c */
bool calls_set_command(const struct call *call);

/* calls_loader.c: images, and the programs in them */
bool calls_set_loader(const struct call *call);
bool calls_image_driver(uint32_t function, void *parameter, result_t *result);
result_t calls_run_program(address_t entry, const struct program_request *request);
result_t calls_tell_module(address_t handler, uint32_t request, uint32_t reason);

/* Make a call, and set *result if it has one. Return false if it isn't one of theirs. */
bool calls_string(const struct call *call, uint32_t *result);
bool calls_store(const struct call *call, uint32_t *result);
bool calls_error(const struct call *call, uint32_t *result);
bool calls_time(const struct call *call, uint32_t *result);
bool calls_io(const struct call *call, uint32_t *result);
bool calls_handler(const struct call *call, uint32_t *result);
bool calls_program(const struct call *call, uint32_t *result);
bool calls_command(const struct call *call, uint32_t *result);
bool calls_decode(const struct call *call, uint32_t *result);
bool calls_store_device(const struct call *call, uint32_t *result);
/* port_tests.c */
bool calls_ports(const struct call *call);
bool calls_loader(const struct call *call, uint32_t *result);
bool calls_file(const struct call *call, uint32_t *result);
bool calls_file_signal(const struct call *call, uint32_t *result);
bool calls_wild(const struct call *call, uint32_t *result);
bool calls_io_signal(const struct call *call, uint32_t *result);

#endif
