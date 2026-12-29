/* Loads a native program into Panos's memory, and runs it. */
#include "run.h"
#include "../io/io_keyboard.h"
#include "../panos/handler_private.h"
#include "../panos/io.h"
#include "../panos/program.h"

enum {
    STACK_SIZE = 512 * 1024,
    ALIGNMENT = 16,
};

/* A file in memory, and where its parts are. */
struct parts {
    const struct object_header *header;
    const uint8_t *code;
    const uint8_t *data;
    const struct symbol *symbols;
    const struct change *changes;
    const char *names;
};

/* A program that is loaded. */
struct loaded {
    struct parts file;
    uint8_t *code;
    uint8_t *data;
    uint8_t *zeros;
    uint8_t *thunks;
    struct library_data *library;
    uint8_t *stack;
    uintptr_t *places; /* of the symbols */
};

static const uint8_t *volatile running_code; /* null if no native code is running */
static volatile uint32_t running_size;

bool native_is_program(const void *file, uint32_t length)
{
    const struct object_header *const header = file;

    return length > sizeof *header && header->magic == OBJECT_MAGIC;
}

static struct parts find_parts(const void *whole)
{
    struct parts file = {.header = whole};

    file.code = (const uint8_t *)(file.header + 1);
    file.data = file.code + file.header->code_size;
    file.symbols = (const struct symbol *)(file.data + file.header->data_size);
    file.changes = (const struct change *)(file.symbols + file.header->symbol_count);
    file.names = (const char *)(file.changes + file.header->change_count);
    return file;
}

/* ---- Loading ---- */

static uint32_t align(uint32_t size)
{
    return (size + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT;
}

/* Gets memory for all of it in one piece, and works out where the parts go. */
static result_t allocate(struct loaded *program)
{
    const struct object_header *const header = program->file.header;
    const uint32_t places_size = align(header->symbol_count * (uint32_t)sizeof(uintptr_t));
    const uint32_t size = align(header->code_size) + align(header->data_size) +
                          align(header->zero_size) + (header->symbol_count * THUNK_SIZE) +
                          align(sizeof *program->library) + places_size + STACK_SIZE;
    address_t address = 0;
    const result_t result = Store_SystemAllocateHere(&address, (int32_t)(size + ALIGNMENT));

    if (result < 0) {
        return result;
    }
    program->code = AT(align(address));
    program->data = program->code + align(header->code_size);
    program->zeros = program->data + align(header->data_size);
    program->thunks = program->zeros + align(header->zero_size);
    program->library =
        (struct library_data *)(void *)(program->thunks + (header->symbol_count * THUNK_SIZE));
    program->places =
        (uintptr_t *)(void *)((uint8_t *)program->library + align(sizeof *program->library));
    program->stack = (uint8_t *)program->places + places_size;
    bytes_copy(program->code, program->file.code, header->code_size);
    bytes_copy(program->data, program->file.data, header->data_size);
    bytes_clear(program->zeros, (uint32_t)(program->stack - program->zeros));
    return 0;
}

static result_t complain(const char *message, const char *name)
{
    static const char end[] = "\n";

    (void)IO_SBlockWrite(&(uint32_t){0}, (stream_t)IO_ErrorStream(), String_LengthS(message),
                         message);
    (void)IO_SBlockWrite(&(uint32_t){0}, (stream_t)IO_ErrorStream(), String_LengthS(name), name);
    (void)IO_SBlockWrite(&(uint32_t){0}, (stream_t)IO_ErrorStream(), 1, end);
    return Program_Error(PROGRAM_WRONG_FILE, "", 0);
}

/* Finds where a symbol is. Those that aren't in the program are in the library. */
static result_t place_symbol(struct loaded *program, uint32_t number)
{
    const struct symbol *const symbol = &program->file.symbols[number];
    uint8_t *const thunk = program->thunks + (number * THUNK_SIZE);
    uint8_t *const sections[] = {
        [SECTION_CODE] = program->code,
        [SECTION_DATA] = program->data,
        [SECTION_ZERO] = program->zeros,
    };

    if (symbol->section != SECTION_NONE) {
        program->places[number] = (uintptr_t)(sections[symbol->section] + symbol->value);
        return 0;
    }
    const char *const name = program->file.names + symbol->name;
    const struct library_entry *const entry = library_find(name);
    if (!entry) {
        return 0; /* it may be something that the program names but never uses */
    }
    if (entry->kind == LIBRARY_DATA) {
        program->places[number] = (uintptr_t)((uint8_t *)program->library + entry->is.offset);
    } else {
        start_make_thunk(thunk, entry);
        program->places[number] = (uintptr_t)thunk;
    }
    return 0;
}

static result_t make_changes(const struct loaded *program)
{
    const struct parts *const file = &program->file;

    for (uint32_t i = 0; i < file->header->change_count; i++) {
        const struct change *const change = &file->changes[i];
        uint8_t *const place =
            (change->section == SECTION_CODE ? program->code : program->data) + change->offset;
        const uintptr_t to = program->places[change->symbol];

        if (to == 0) {
            return complain("The program needs something that isn't in it: ",
                            file->names + file->symbols[change->symbol].name);
        }
        if (change->kind == CHANGE_WORD) {
            bytes_put(place, 4, bytes_get(place, 4) + ADDRESS_OF(to));
        } else {
            start_change(place, (enum change_kind)change->kind, to);
        }
    }
    return 0;
}

/* ---- Running ---- */

struct start {
    const struct loaded *program;
    const struct program_request *request;
    uintptr_t entry;
};

/* Does the program use something with this name? */
static bool uses(const struct loaded *program, const char *name)
{
    const struct parts *const file = &program->file;

    for (uint32_t i = 0; i < file->header->symbol_count; i++) {
        if (String_EqualCS(name, String_LengthS(name), file->names + file->symbols[i].name)) {
            return true;
        }
    }
    return false;
}

static result_t enter(const void *argument)
{
    const struct start *const start = argument;
    const uintptr_t stack = (uintptr_t)(start->program->stack + STACK_SIZE);

    library_start(start->program->library, start->request, uses(start->program, "PASCAL_INIT"));
    running_size = start->program->file.header->code_size;
    running_code = start->program->code;
    library_exit(start_enter(start->entry, stack, library_data->argument_count,
                             ADDRESS_OF(library_data->arguments)));
    return 0;
}

static uintptr_t find_main(const struct loaded *program)
{
    const struct parts *const file = &program->file;

    for (uint32_t i = 0; i < file->header->symbol_count; i++) {
        const char *const name = file->names + file->symbols[i].name;

        if (file->symbols[i].section == SECTION_CODE && file->symbols[i].name != 0 &&
            String_LengthS(name) == 4 && String_EqualCC(name, 4, "main", 4)) {
            return program->places[i];
        }
    }
    return 0;
}

static result_t prepare(struct loaded *program, const void *file)
{
    program->file = find_parts(file);
    if (program->file.header->machine != (uint32_t)target_machine ||
        program->file.header->version != OBJECT_VERSION) {
        return complain("The program is for another kind of processor", "");
    }
    const result_t result = allocate(program);
    if (result < 0) {
        return result;
    }
    for (uint32_t i = 0; i < program->file.header->symbol_count; i++) {
        const result_t placed = place_symbol(program, i);

        if (placed < 0) {
            return placed;
        }
    }
    const result_t changed = make_changes(program);
    start_sync(program->code, (uint32_t)((uint8_t *)program->library - program->code));
    return changed;
}

result_t native_run(result_t *ended, const void *file, uint32_t length,
                    const struct program_request *request)
{
    struct loaded program;
    struct library_data *const caller_library = library_data;
    const uint8_t *const caller_code = running_code;
    const uint32_t caller_size = running_size;
    struct start start = {.program = &program, .request = request};

    (void)length;
    const result_t result = prepare(&program, file);
    if (result < 0) {
        return result;
    }
    start.entry = find_main(&program);
    if (start.entry == 0) {
        return complain("The program has no main", "");
    }
    *ended = program_runner->run_protected(enter, &start);
    running_code = 0;
    library_finish();
    library_data = caller_library;
    running_size = caller_size;
    running_code = caller_code;
    return 0;
}

/* ---- Escape ---- */

/* The program is told now, as it may never ask Panos for anything. */
static void escape(void)
{
    Program_Stop(Handler_WaitingEventError());
}

uintptr_t native_interrupted(uintptr_t place)
{
    if (running_code && handler_event_waiting != 0 &&
        place - (uintptr_t)running_code < running_size) {
        return (uintptr_t)escape;
    }
    return place;
}
