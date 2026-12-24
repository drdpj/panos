/* Makes the recorded calls of Loader. calls.h explains them. The programs do nothing: they only
   record what they are given. loader_original.py has the same. */
#include "../panos/dump.h"
#include "../panos/loader_private.h"
#include "calls.h"

enum {
    TEST_ERROR = 99, /* these two are IO's and File's */
    NOT_FOUND = 3,
};

/* What a program ends with, and which of the calls of the modules' handlers fails. */
static struct {
    result_t ended;
    uint32_t failing; /* the first is 1. 0 if it has been, or if none does */
    result_t failure;
} outcome;

/* The file of the device "test:", whatever its name. */
static struct {
    const char *content; /* null if the files are those in calls_tree.c */
    uint32_t length;
    uint32_t kind;
    uint32_t said_length; /* what the device says that its length is */
    bool fails;
} image;

static void forget(void)
{
    outcome.ended = 0;
    outcome.failing = 0;
    outcome.failure = 0;
    image.content = 0;
    loader_program = NIL;
    loader_program_modules = NIL;
    loader_panos_modules = NIL;
}

/* Sets something about the programs. Returns false if the recording isn't about this. */
bool calls_set_loader(const struct call *call)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_START:
        forget();
        return true;
    case P_PANOS_MODULES:
        loader_panos_modules = a[0];
        return true;
    case P_OUTCOME:
        outcome.ended = (result_t)a[0];
        outcome.failing = a[1];
        outcome.failure = (result_t)a[2];
        return true;
    case P_IMAGE:
        image.content = call->text;
        image.length = call->text_length;
        image.kind = a[0];
        image.said_length = a[1];
        image.fails = a[2] != 0;
        return true;
    default:
        return false;
    }
}

/* ---- The file ---- */

static result_t load(const struct driver_block *block)
{
    if (image.fails) {
        return PANOS_ERROR(FACILITY_IO, TEST_ERROR);
    }
    if (image.length > block->length) {
        return PANOS_ERROR(FACILITY_IO, IO_NO_ROOM);
    }
    calls_poke(block->address, image.content, image.length);
    return 0;
}

static result_t give_information(struct driver_information *information)
{
    const struct driver_information known = {.kind = image.kind, .length = image.said_length};

    if (image.kind == FILE_IS_MISSING) {
        return PANOS_ERROR(FACILITY_FILE, NOT_FOUND);
    }
    *information = known;
    return 0;
}

/* Answers for the device, if there is a file here and this function is about files. */
bool calls_image_driver(uint32_t function, void *parameter, result_t *result)
{
    if (!image.content) {
        return false;
    }
    switch (function) {
    case DRIVER_LOAD:
        *result = load(parameter);
        return true;
    case DRIVER_GET_INFORMATION:
        *result = give_information(parameter);
        return true;
    case DRIVER_FILE_ADDRESS:
        *result = PANOS_ERROR(FACILITY_FILE, NOT_FOUND);
        return true;
    default:
        return false;
    }
}

/* ---- The programs ---- */

static void record_word(uint32_t word)
{
    for (int i = 0; i < 4; i++) {
        calls_write((uint8_t)(word >> (8 * i)));
    }
}

static void record_text(const struct program_text *text)
{
    uint32_t length = String_LengthC(text->text, text->count);

    for (uint32_t i = 0; i < length; i++) {
        calls_write((uint8_t)text->text[i]);
    }
    calls_write('|');
}

result_t calls_run_program(address_t entry, const struct program_request *request)
{
    calls_write('R');
    record_word(entry);
    record_text(&request->name);
    record_text(&request->file);
    record_text(&request->arguments);
    return outcome.ended;
}

/* The handler of a module is told that its program starts or stops. */
result_t calls_tell_module(address_t handler, uint32_t request, uint32_t reason)
{
    calls_write('L');
    record_word(handler);
    record_word(request);
    record_word(reason);
    if (outcome.failing == 0) {
        return 0;
    }
    outcome.failing--;
    return outcome.failing == 0 ? outcome.failure : 0;
}

/* ---- The calls ---- */

static void visit_module(uint32_t module, void *argument)
{
    calls_write('M');
    record_word(module);
    record_word(ADDRESS_OF(argument));
}

static result_t run_file(const uint32_t *a)
{
    const struct program_request request = {
        .information = a[1] == NIL ? 0 : AT(a[1]),
        .file = {AT(a[2]), a[3]},
        .name = {AT(a[4]), a[5]},
        .arguments = {AT(a[6]), a[7]},
    };

    return Loader_RunFile(AT(a[0]), &request);
}

/* NOLINTNEXTLINE(readability-function-size): it is a table */
bool calls_loader(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Loader_DeclareData:
        *result = (uint32_t)Loader_DeclareData(AT(a[0]), a[1], AT(a[2]), a[3], a[4]);
        break;
    case P_Loader_DeclareProc:
        *result = (uint32_t)Loader_DeclareProc(AT(a[0]), a[1], AT(a[2]), a[3], a[4], a[5]);
        break;
    case P_Loader_DeclarePanosData:
        Loader_DeclarePanosData(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]));
        break;
    case P_Loader_XDeclareData:
        Loader_XDeclareData(AT(a[0]), a[1], AT(a[2]), a[3], a[4]);
        break;
    case P_Loader_XDeclareProc:
        Loader_XDeclareProc(AT(a[0]), a[1], AT(a[2]), a[3], a[4], a[5]);
        break;
    case P_Loader_FindProcedure:
        *result = (uint32_t)Loader_FindProcedure(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]));
        break;
    case P_Loader_PushEnvironment:
        *result = (uint32_t)Loader_PushEnvironment();
        break;
    case P_Loader_PopEnvironment:
        Loader_PopEnvironment();
        break;
    case P_Loader_RunFile:
        *result = (uint32_t)run_file(a);
        break;
    case P_Loader_ForEachModule:
        Loader_ForEachModule(visit_module, AT(a[0]));
        break;
    case P_Loader_GetProgramInfo:
        Loader_GetProgramInfo(AT(a[0]));
        break;
    case P_Dump_Dump:
        *result = (uint32_t)Dump_Dump(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_Dump_XDump:
        Dump_XDump(AT(a[0]), a[1], a[2], a[3]);
        break;
    default:
        return false;
    }
    return true;
}
