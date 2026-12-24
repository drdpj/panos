/* Loads one of Acorn's programs with the C, and compares the memory with what Acorn's Loader left.
   real_programs.py uses it, and says how it is compiled.
   usage: real_programs BEFORE AFTER IMAGE MODULES
   It writes the result, the program's procedure, how many modules were told, and how many bytes are
   different. */
#include "../../panos/loader_private.h"
#include "../../panos/machine.h"
#include "../script.h"
#include <stdio.h>
#include <stdlib.h>

enum {
    MEMORY = 0x100000,
    MODULES = 0xA000, /* real_programs.py has all of these */
    MODULES_END = 0xF000,
    HEAP = 0x80000,
    HEAP_TOP = 0xF8000,
    HEAP_END_VALUE = 0x12345,
    STACK = 0x70000,
    HIGHEST_STACK = 0xFFFFF0,
};

static uint8_t memory[MEMORY];
static uint8_t wanted[MEMORY];
static uint8_t image[MEMORY];
static uint32_t image_length;
static address_t entry;
static uint32_t told;

/* ---- What Loader uses ---- */

result_t real_set_event(uint32_t event, uint32_t status);
result_t real_file_address(address_t *address, uint32_t *length, const char *name, uint32_t count);

result_t real_set_event(uint32_t event, uint32_t status)
{
    (void)event;
    (void)status;
    return 0;
}

result_t real_file_address(address_t *address, uint32_t *length, const char *name, uint32_t count)
{
    (void)name;
    (void)count;
    *address = 0;
    *length = 0;
    return LOADER_ERROR(LOADER_NOT_A_FILE);
}

static result_t file_information(struct file_information *information, const char *name,
                                 uint32_t count)
{
    (void)name;
    (void)count;
    information->length = image_length;
    return FILE_IS_FILE;
}

static result_t load_file(const char *name, uint32_t count, uint32_t length, address_t address)
{
    (void)name;
    (void)count;
    for (uint32_t i = 0; i < length; i++) {
        memory[address + i] = image[i];
    }
    return 0;
}

static address_t stack(void)
{
    return HIGHEST_STACK;
}

static void write_character(uint8_t c)
{
    putchar(c);
}

static void stop(void)
{
    exit(2);
}

/* ---- Programs ---- */

static const struct module *find_module(uint32_t number)
{
    return AT(number);
}

static result_t tell(address_t handler, uint32_t request, uint32_t reason,
                     struct environment *place, struct environment *cause)
{
    (void)handler;
    (void)request;
    (void)reason;
    (void)place;
    (void)cause;
    told++;
    return 0;
}

static result_t run_program(address_t procedure, const struct program_request *request)
{
    (void)request;
    entry = procedure;
    return 0;
}

/* ---- The comparison ---- */

static uint32_t read_file(const char *name, uint8_t *to)
{
    FILE *file = fopen(name, "rb");

    if (!file) {
        exit(1);
    }
    uint32_t length = (uint32_t)fread(to, 1, MEMORY, file);
    fclose(file);
    return length;
}

static uint32_t differences(uint32_t from, uint32_t to)
{
    uint32_t count = 0;

    for (uint32_t i = from; i < to; i++) {
        count += memory[i] != wanted[i];
    }
    return count;
}

int main(int count, char **arguments)
{
    static const struct program_runner runner = {
        .module = find_module,
        .call_condition_handler = tell,
        .run_program = run_program,
    };
    static const struct script loading = {
        .file_information = file_information,
        .load_file = load_file,
        .stack = stack,
        .write = write_character,
        .stop = stop,
    };
    const struct program_text name = {"image", 6};
    const struct program_request request = {.file = name, .name = name, .arguments = name};
    result_t ended = 0;

    if (count != 5) {
        return 1;
    }
    Machine_Base = memory;
    (void)read_file(arguments[1], memory);
    (void)read_file(arguments[2], wanted);
    image_length = read_file(arguments[3], image);
    script = &loading;
    program_runner = &runner;
    Store_Initialise(MODULES, MODULES_END, HEAP, HEAP_TOP);
    loader_panos_modules = (address_t)strtoul(arguments[4], 0, 0);
    Loader_DeclarePanosData("Store", 5, "CurrentHeapEnd", 14, AT(HEAP_END_VALUE));
    Error_Initialise();
    (void)Loader_PushEnvironment();
    result_t result = Loader_RunFile(&ended, &request);
    loader_current()->stack = STACK;
    printf("%x %x %u %u\n", (unsigned)result, entry, told,
           differences(MODULES, MODULES_END) + differences(HEAP, HEAP_TOP));
    return 0;
}
