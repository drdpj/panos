/* Loader: what is known about the programs that are loaded. From Panos 1.40, module 19 (033C0 to
   047B4). loader_run.c, loader_image.c, loader_relocate.c, loader_find.c and loader_declare.c have
   the rest. */
#include "handler.h"
#include "loader_private.h"
#include "machine.h"

address_t loader_program = NIL;

/* ---- Environments ---- */

/* Makes room to say what there is of a program that is about to be loaded. "in_store" isn't set
   until it is known, as in the original. Acorn: 045C2 */
result_t Loader_PushEnvironment(void)
{
    address_t address;
    result_t result = Store_SystemAllocateHere(&address, sizeof(struct loaded_program));

    if (result < 0) {
        return result;
    }
    struct loaded_program *program = AT(address);
    program->outer = loader_program;
    program->modules = NIL;
    program->module_count = 0;
    program->has_own_block = false;
    for (uint32_t i = 0; i < SECTION_COUNT; i++) {
        program->sections[i].address = NIL;
        program->sections[i].size = 0;
    }
    program->stack = NIL;
    program->entry = 0;
    loader_program = address;
    return 0;
}

/* Gives back the entries of a program's modules. Acorn: 04663 */
static void free_modules(address_t modules)
{
    while (modules != NIL) {
        const struct module_entry *entry = AT(modules);
        address_t next = entry->next;

        (void)Store_SystemDeallocate(modules);
        modules = next;
    }
}

/* Forgets the newest program. Its modules are told that it has ended, but not if an event has
   ended it. Its other store goes with Store's environment. Acorn: 04612, 0464A */
void Loader_PopEnvironment(void)
{
    static const char message[] = "Loader.PopEnvironment fails";
    address_t program = loader_program;

    if (program == NIL) {
        Debug_Panic(message, sizeof message - 1);
        return;
    }
    if (handler_event_waiting == 0) {
        (void)loader_call_handlers(AT(program), CONDITION_STOP);
    }
    loader_program = loader_current()->outer;
    free_modules(((const struct loaded_program *)AT(program))->modules);
    loader_forget_names(program);
}

/* ---- About the program ---- */

/* There must be one. */
struct loaded_program *loader_current(void)
{
    return AT(loader_program);
}

/* Calls a procedure for every module of the program that is running. Acorn: 04714 */
void Loader_ForEachModule(void (*procedure)(uint32_t module, void *argument), void *argument)
{
    static const char message[] = "Loader.ScanModuleTableEntries fails";

    if (loader_program == NIL) {
        Debug_Panic(message, sizeof message - 1);
        return;
    }
    address_t module = loader_current()->modules;
    while (module != NIL) {
        const struct module_entry *entry = AT(module);

        procedure(module, argument);
        module = entry->next;
    }
}

/* Acorn: 04743 */
void Loader_GetProgramInfo(struct loader_information *information)
{
    static const char message[] = "Loader.GetProgramInfo fails";

    if (loader_program == NIL) {
        Debug_Panic(message, sizeof message - 1);
        return;
    }
    const struct loaded_program *program = loader_current();
    for (uint32_t i = 0; i < SECTION_COUNT; i++) {
        information->sections[i] = program->sections[i];
    }
    information->stack = program->stack;
    information->entry = program->entry;
}
