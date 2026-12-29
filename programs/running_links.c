/* The module that has Panos's procedures, and the names that the Loader finds them by. In 1.4 the
   names were in module 52, and module 29 passed the calls on.

   A program's module can also name its own start and variables in the same way as Panos's modules
   did when it was written: "_IO", "data" and "debug". They are here, and do nothing. */
#include "link.h"
#include "running.h"
#include "running_private.h"

/* The code for a procedure. */
enum {
    CODE_SUPERVISOR_CALL = 0xE2,
    CODE_RETURN = 0x32, /* RXP, and then how many bytes of arguments to take away */
    SUPERVISOR_CALL_SIZE = 2,
    CODE_SIZE = 4,
    MOST_OWN_PROCEDURES = 4,
    MOST_PROCEDURES = 320,
};

/* A module has these words before its links. handler_modules.c says what they are. */
enum {
    WORDS_BEFORE_LINKS = 3,
    LINKS_SIZE = 4 * (WORDS_BEFORE_LINKS + 1),
    UNUSED_SIZE = 16,
};

static const struct link_file *const files[LINK_FILE_COUNT] = {
    &link_io,        &link_file, &link_directory, &link_program, &link_store,
    &link_arguments, &link_time, &link_text,      &link_system,
};

uint32_t running_panos_module;
address_t running_return_address;

static address_t code;          /* of the module */
static uint32_t code_count;     /* how many pieces of it there are */
static address_t heap_end_copy; /* of the only variable of Panos that programs can see */
static address_t unused_data;   /* what the names that do nothing stand for */
static address_t empty;         /* a procedure that does nothing */
static link_call_t calls[MOST_PROCEDURES];

/* ---- Calling them ---- */

/* The caller's module and address are on the stack, and then the arguments. */
void running_call_panos(void)
{
    const uint32_t number = (running_cpu.pc - code) / CODE_SIZE;
    const uint32_t *arguments = AT(running_stack_pointer() + 8);

    running_resumed = false;
    const uint32_t result = calls[number](arguments);
    if (!running_resumed) {
        running_cpu.r[0] = result;
        running_cpu.pc += SUPERVISOR_CALL_SIZE;
    }
    running_show_variables();
}

void running_show_variables(void)
{
    *(address_t *)AT(heap_end_copy) = Store_CurrentHeapEnd;
}

/* ---- Making the module ---- */

/* The heap has room for all of this when Panos starts. */
static address_t allocate(uint32_t size)
{
    address_t address = NIL;

    Storage_Allocate(&address, size);
    uint8_t *bytes = AT(address);
    for (uint32_t i = 0; i < size; i++) {
        bytes[i] = 0;
    }
    return address;
}

/* Adds a piece of code, and returns the procedure's descriptor. */
static address_t add_code(uint32_t call, link_call_t procedure, uint32_t words)
{
    static const char message[] = "too many procedures for programs";
    const uint32_t offset = code_count * CODE_SIZE;

    if (code_count == MOST_PROCEDURES) {
        Debug_Panic(message, sizeof message - 1);
    }
    uint8_t *to = AT(code + offset);

    to[0] = CODE_SUPERVISOR_CALL;
    to[1] = (uint8_t)call;
    to[2] = CODE_RETURN;
    to[3] = (uint8_t)(4 * words);
    calls[code_count] = procedure;
    code_count++;
    return running_panos_module | offset << 16;
}

static uint32_t do_nothing(const uint32_t *a)
{
    (void)a;
    return 0;
}

static void make_module(void)
{
    const address_t links = allocate(LINKS_SIZE);

    unused_data = allocate(UNUSED_SIZE);
    code = allocate(MOST_PROCEDURES * CODE_SIZE);
    (void)Store_SystemAllocateModule(&running_panos_module);
    struct module *module = AT(running_panos_module);
    module->data = unused_data;
    module->links = links + (4 * WORDS_BEFORE_LINKS);
    module->code = code;
    code_count = 0;
    running_return_address = code;
    (void)add_code(CALL_RETURN, do_nothing, 0);
    empty = add_code(CALL_PANOS, do_nothing, 0);
}

/* ---- Panos's own procedures ---- */

static void (*own_procedures[MOST_OWN_PROCEDURES])(void);
static address_t own_addresses[MOST_OWN_PROCEDURES];

address_t running_own_procedure(void (*procedure)(void))
{
    for (uint32_t i = 0; i < MOST_OWN_PROCEDURES; i++) {
        if (!own_procedures[i]) {
            own_procedures[i] = procedure;
            own_addresses[i] = add_code(CALL_OWN, 0, 0);
        }
        if (own_procedures[i] == procedure) {
            return own_addresses[i];
        }
    }
    return NIL;
}

void running_call_own(void)
{
    const uint32_t offset = running_cpu.pc - code;

    for (uint32_t i = 0; i < MOST_OWN_PROCEDURES; i++) {
        if (own_addresses[i] >> 16 == offset) {
            own_procedures[i]();
        }
    }
    running_cpu.pc += SUPERVISOR_CALL_SIZE;
}

/* ---- Finding them, for native programs ---- */

static link_call_t find_in(const struct link_module *module, const char *name)
{
    const bool signals = name[0] == 'X';
    const uint32_t length = String_LengthS(name);

    for (uint32_t i = 0; i < module->count; i++) {
        const struct link_procedure *procedure = &module->procedures[i];

        if (String_EqualCS(name, length, procedure->name)) {
            return procedure->plain.call;
        }
        if (signals && String_EqualCS(name + 1, length - 1, procedure->name)) {
            return procedure->signalling.call;
        }
    }
    return 0;
}

link_call_t running_find_procedure(const char *name)
{
    link_call_t found = 0;

    for (uint32_t i = 0; i < LINK_FILE_COUNT && !found; i++) {
        for (uint32_t j = 0; j < files[i]->count && !found; j++) {
            found = find_in(&files[i]->modules[j], name);
        }
    }
    return found;
}

/* ---- Naming them ---- */

/* Copies a text without the zero at its end, and returns the place after it. */
static char *append(char *to, const char *text)
{
    for (; *text; text++) {
        *to = *text;
        to++;
    }
    return to;
}

/* Puts a name in the heap, after its length. It is in two parts. */
static address_t copy_name(const char *before, const char *name)
{
    const uint32_t length = String_LengthS(before) + String_LengthS(name);
    const address_t address = allocate(1 + length);
    char *to = AT(address);

    *to = (char)length;
    (void)append(append(to + 1, before), name);
    return address;
}

static void add_name(struct loader_module *module, address_t name, address_t plain,
                     address_t signalling)
{
    const address_t address = allocate(sizeof(struct loader_procedure));
    struct loader_procedure *procedure = AT(address);

    procedure->next = module->procedures;
    procedure->name = name;
    procedure->procedure = plain;
    procedure->signalling = signalling;
    module->procedures = address;
}

static void add_unused_data(struct loader_module *module, const char *name)
{
    const address_t address = allocate(sizeof(struct loader_data));
    struct loader_data *data = AT(address);

    data->next = module->data;
    data->name = copy_name("", name);
    data->value = unused_data;
    module->data = address;
}

static struct loader_module *add_module(const char *name)
{
    const address_t address = allocate(sizeof(struct loader_module));
    struct loader_module *module = AT(address);

    module->next = loader_panos_modules;
    module->name = copy_name("", name);
    module->data = NIL;
    module->procedures = NIL;
    loader_panos_modules = address;
    add_unused_data(module, "data");
    add_unused_data(module, "debug");
    add_name(module, copy_name("_", name), empty, empty);
    return module;
}

/* Two files can have parts of the same module. Then they are next to each other. */
static struct loader_module *find_or_add_module(const char *name)
{
    if (loader_panos_modules != NIL) {
        struct loader_module *last = AT(loader_panos_modules);
        const uint8_t *its_name = AT(last->name);

        if (String_EqualCS((const char *)its_name + 1, its_name[0], name)) {
            return last;
        }
    }
    return add_module(name);
}

static void add_procedures(const struct link_module *from)
{
    struct loader_module *module = find_or_add_module(from->name);

    for (uint32_t i = 0; i < from->count; i++) {
        const struct link_procedure *procedure = &from->procedures[i];
        const address_t plain = add_code(CALL_PANOS, procedure->plain.call, procedure->plain.words);
        const address_t signalling =
            add_code(CALL_PANOS, procedure->signalling.call, procedure->signalling.words);

        add_name(module, copy_name("", procedure->name), plain, signalling);
    }
}

void running_start(void)
{
    static const char store[] = "Store";
    static const char heap_end[] = "CurrentHeapEnd";

    loader_panos_modules = NIL;
    make_module();
    for (uint32_t i = 0; i < LINK_FILE_COUNT; i++) {
        for (uint32_t j = 0; j < files[i]->count; j++) {
            add_procedures(&files[i]->modules[j]);
        }
    }
    heap_end_copy = allocate(sizeof(address_t));
    Loader_DeclarePanosData(store, sizeof store - 1, heap_end, sizeof heap_end - 1,
                            AT(heap_end_copy));
    running_show_variables();
}
