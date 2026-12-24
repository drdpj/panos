/* A test can put a script in place of the machine, and of the modules that aren't converted yet.
   x86/machine.c, host.c and stand_ins.c look here first. A procedure that is null isn't replaced.
 */
#ifndef SCRIPT_H
#define SCRIPT_H

#include "../panos/file.h"
#include "../panos/machine.h"

struct program_request; /* panos/program_private.h has it */

struct script {
    void (*write)(uint8_t c);
    result_t (*byte)(uint32_t a, uint32_t *x, uint32_t *y, uint32_t *carry);
    address_t (*stack)(void);
    void (*stop)(void);
    void (*signal)(result_t error, uint32_t arguments);
    void (*range_error)(void);
    void (*for_each_module)(void (*procedure)(uint32_t module, void *argument), void *argument);
    uint32_t (*last_error)(char *text, uint32_t size);
    void (*read_clock)(struct time_stamp *stamp);
    void (*set_clock)(const struct time_stamp *stamp);
    result_t (*file_information)(struct file_information *information, const char *name,
                                 uint32_t count);
    result_t (*load_file)(const char *name, uint32_t count, uint32_t length, address_t address);
    result_t (*read_file)(uint32_t file, uint32_t offset, uint32_t length, void *to,
                          uint32_t *done);
    result_t (*write_file)(uint32_t file, uint32_t offset, uint32_t length, const void *from);
    result_t (*file_length)(uint32_t file, uint32_t *length);
    result_t (*flush_file)(uint32_t file);
    result_t (*close_file)(uint32_t file);
    result_t (*check_name)(const char *name, uint32_t count, bool logical);
    result_t (*run_image)(result_t *ended, const struct program_request *request);
    result_t (*obey_file)(result_t *ended, const struct program_request *request);
    result_t (*push_loader)(void);
    void (*pop_loader)(void);
};

extern const struct script *script; /* null when no test is running */

#endif
