/* Loader: running a program from its file. From Panos 1.40, module 19 (03AA5 to 03C03, and 044F5 to
   045C2). */
#include "file.h"
#include "handler.h"
#include "loader_private.h"
#include "machine.h"
#include "utils.h"

enum {
    FILE_NAME_SIZE = 164,
    IMAGE_ALIGNMENT = 16,
};

bool (*loader_is_native)(const void *file, uint32_t length);
result_t (*loader_run_native)(result_t *ended, const void *file, uint32_t length,
                              const struct program_request *request);
bool (*loader_own_program)(result_t *ended, const struct program_request *request);

/* Makes an error say that it was a procedure of Loader that the caller used. Acorn: 03408 */
static result_t through_loader(result_t error)
{
    const uint32_t interface = 0xFFu << 20;

    if (error >= 0) {
        return error;
    }
    return (result_t)(((uint32_t)error & ~interface) | (uint32_t)FACILITY_LOADER << 20);
}

/* ---- The modules ---- */

/* The condition handler of a module, which is in the word before its links. 0 if it has none. */
static address_t handler_of(const struct module_entry *entry)
{
    const address_t *handler = AT(entry->module.links - (address_t)sizeof *handler);

    return *handler;
}

/* Tells the modules of a program that it is about to start, or that it has ended. Entries that have
   the same links are one module, which is told once. If a module can't start, the ones after it
   won't be told of the end, and nor will that one. Acorn: 03AA5 */
result_t loader_call_handlers(struct loaded_program *program, uint32_t request)
{
    const uint32_t count = program->module_count;
    address_t next = program->modules;
    uint32_t i = 0;

    while (i < count) {
        const struct module_entry *entry = AT(next);
        const address_t links = entry->module.links;
        const address_t handler = handler_of(entry);

        if (handler != 0) {
            result_t result = program_runner->call_condition_handler(handler, request, 0, 0, 0);

            if (request == CONDITION_START && result < 0) {
                program->module_count = i;
                return result;
            }
        }
        do {
            next = entry->next;
            entry = AT(next);
            i++;
        } while (i < count && entry->module.links == links);
    }
    return 0;
}

/* ---- The file ---- */

/* Finds how long a file is. */
static result_t find_length(uint32_t *length, const struct program_request *request,
                            const char *name)
{
    struct file_information information;
    struct time_stamp date;

    if (request->information) {
        *length = request->information->length;
        return 0;
    }
    result_t result = File_GetFileInformation(&information, &date, name, FILE_NAME_SIZE);
    if (result < 0) {
        return result;
    }
    *length = information.length;
    return result == FILE_IS_FILE ? 0 : LOADER_ERROR(LOADER_NOT_A_FILE);
}

/* Gets a block that begins at a multiple of 16. */
static result_t allocate_aligned(address_t *address, uint32_t length)
{
    address_t block;
    result_t result = Store_SystemAllocateHere(&block, (int32_t)(length + IMAGE_ALIGNMENT - 1));

    if (result < 0) {
        return result;
    }
    *address = (block + IMAGE_ALIGNMENT - 1) / IMAGE_ALIGNMENT * IMAGE_ALIGNMENT;
    if (*address != block) {
        Store_SystemDeallocateBottom(block, *address);
    }
    return 0;
}

/* Loads the file, unless it is one that is in memory already. Acorn: 03B1B */
static result_t load(struct image *image, const struct program_request *request)
{
    char name[FILE_NAME_SIZE];

    Utils_AddExtension(request->file.text, request->file.count, "-rif", name, sizeof name);
    image->in_store =
        File_StoreFileAddress(&image->address, &image->length, name, sizeof name) >= 0;
    if (image->in_store) {
        return 0;
    }
    result_t result = find_length(&image->length, request, name);
    if (result < 0) {
        return result;
    }
    result = allocate_aligned(&image->address, image->length);
    if (result < 0) {
        return result;
    }
    result = File_LoadFile(name, sizeof name, image->length, image->address);
    return result < 0 ? result : 0;
}

/* ---- Running it ---- */

/* Sets what the Escape key does. Only images that are programs can be run. Acorn: 0454B */
static result_t allow_escape(uint32_t kind)
{
    switch (kind) {
    case IMAGE_PROGRAM:
        return Handler_SetEventStatus(EVENT_ESCAPE, EVENT_SIGNALLED);
    case IMAGE_WITHOUT_ESCAPE:
        return Handler_SetEventStatus(EVENT_ESCAPE, EVENT_OFF);
    case IMAGE_DRIVER:
        return Error_WithText(FACILITY_LOADER, LOADER_IS_DRIVER, "", 1);
    default:
        return Error_WithText(FACILITY_LOADER, LOADER_IS_SYSTEM, "", 1);
    }
}

static result_t run(result_t *ended, const struct program_request *request)
{
    struct image image;
    address_t entry = 0;
    uint32_t kind = 0;
    result_t result = load(&image, request);

    if (result < 0) {
        return result;
    }
    if (loader_is_native && loader_is_native(AT(image.address), image.length)) {
        (void)Handler_SetEventStatus(EVENT_ESCAPE, EVENT_SIGNALLED);
        return loader_run_native(ended, AT(image.address), image.length, request);
    }
    result = loader_prepare(&image, &entry, &kind);
    if (result < 0) {
        return result;
    }
    struct loaded_program *program = loader_current();
    program->stack = Machine_StackPointer();
    program->entry = entry;
    result = allow_escape(kind);
    if (result < 0) {
        return result;
    }
    result = loader_call_handlers(program, CONDITION_START);
    if (result < 0) {
        return result;
    }
    *ended = program_runner->run_program(entry, request);
    return 0;
}

/* Runs the program in a file. If its name has no extension, that is "-rif".

   DIFFERENT: a machine can have programs of its own, which aren't images. If it can't run the code
   in an image, that is the error for a file that isn't a program. Also, the original only finds
   that it has no environment after it has written over the start of memory. Acorn: 044F5 */
result_t Loader_RunFile(result_t *ended, const struct program_request *request)
{
    static const char message[] = "Loader.Run fails - environment inconsistent";

    if (loader_own_program && loader_own_program(ended, request)) {
        return 0;
    }
    if (!program_runner->run_program) {
        return Program_Error(PROGRAM_WRONG_FILE, request->file.text, request->file.count);
    }
    if (loader_program == NIL) {
        Debug_Panic(message, sizeof message - 1);
    }
    return through_loader(run(ended, request));
}
