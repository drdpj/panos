/* Loader: giving names to things, so that programs can use them. From Panos 1.40, module 19 (03485
   to 0381B, and 0467D to 04714).

   What a program declares goes when it ends. Until then the programs that it runs can use it. */
#include "loader_private.h"
#include "machine.h"

enum {
    DATA_ARGUMENTS = 5, /* words, for an error that is signalled */
    PROC_ARGUMENTS = 6,
};

address_t loader_program_modules = NIL;

/* ---- Names ---- */

/* Finds the length of a name, which ends at a zero or at the end of its array. Returns false if it
   isn't a good one: it is empty, or has a character that can't be printed.

   DIFFERENT: if the array has no elements, the original goes on after it until there is a zero or a
   bad character.

   DIFFERENT too: a name of more than 255 characters isn't good. The original copies the name of a
   module to a buffer of 256 bytes without a check, so a longer one overwrites the stack. It keeps
   the length of any other name in a byte, so it loses the end of a longer one. Acorn: 03577 */
static bool measure_name(uint32_t *length, const char *name, uint32_t count)
{
    uint32_t i = 0;

    while (i < count && name[i] != 0) {
        if (name[i] < ' ' || name[i] > '~') {
            return false;
        }
        i++;
    }
    *length = i;
    return i > 0 && i <= LONGEST_NAME;
}

/* Allocates a record, and puts a name after it. Returns NIL in *address if there is no room.
   Acorn: 0346A */
static result_t allocate(address_t *address, uint32_t size, const char *name, uint32_t length)
{
    result_t result = Store_SystemAllocate(address, (int32_t)(size + 1 + length));

    if (result >= 0) {
        (void)loader_make_name(AT(*address + size), name, length);
    }
    return result;
}

/* ---- Records ---- */

/* Finds a module that a program has named, or makes one. Acorn: 03485, 03674 */
static result_t find_or_add_module(struct loader_module **module, const char *name, uint32_t length)
{
    struct loader_name wanted;
    address_t address;

    (void)loader_make_name(&wanted, name, length);
    *module = loader_find_module(loader_program_modules, &wanted);
    if (*module) {
        return 0;
    }
    result_t result = allocate(&address, sizeof **module, name, length);
    if (result < 0) {
        return result;
    }
    *module = AT(address);
    (*module)->next = loader_program_modules;
    (*module)->name = address + (address_t)sizeof **module;
    (*module)->data = NIL;
    (*module)->procedures = NIL;
    loader_program_modules = address;
    return 0;
}

/* Puts a new name first in a module's list, so that it hides an older one. Those of Panos don't say
   which program made them. Acorn: 034CF */
static result_t add_data(struct loader_module *module, const char *name, uint32_t length,
                         uint32_t value, bool is_panos)
{
    const uint32_t whole = sizeof(struct loader_data);
    const uint32_t size = is_panos ? whole - (uint32_t)sizeof(address_t) : whole;
    address_t address;
    result_t result = allocate(&address, size, name, length);

    if (result < 0) {
        return result;
    }
    struct loader_data *data = AT(address);
    data->next = module->data;
    data->name = address + size;
    data->value = value;
    if (!is_panos) {
        data->program = loader_program;
    }
    module->data = address;
    return 0;
}

/* The same, for a procedure. Acorn: 03529 */
static result_t add_procedure(struct loader_module *module, const char *name, uint32_t length,
                              address_t procedure, address_t signalling)
{
    const uint32_t size = sizeof(struct loader_procedure);
    address_t address;
    result_t result = allocate(&address, size, name, length);

    if (result < 0) {
        return result;
    }
    struct loader_procedure *made = AT(address);
    made->next = module->procedures;
    made->name = address + size;
    made->procedure = procedure;
    made->signalling = signalling;
    made->program = loader_program;
    module->procedures = address;
    return 0;
}

/* ---- Declaring ---- */

/* Gives something of a program a name. The value is usually an address. Acorn: 036CF */
result_t Loader_DeclareData(const char *module, uint32_t module_count, const char *name,
                            uint32_t name_count, uint32_t value)
{
    uint32_t module_length;
    uint32_t name_length;
    struct loader_module *found;

    if (!measure_name(&module_length, module, module_count) ||
        !measure_name(&name_length, name, name_count)) {
        return LOADER_ERROR(LOADER_BAD_NAME);
    }
    result_t result = find_or_add_module(&found, module, module_length);
    if (result < 0) {
        return result;
    }
    return add_data(found, name, name_length, value, false);
}

/* Gives a program's procedure a name, and another that signals its errors the same name with an X.
   Either can be 0. Acorn: 03773 */
result_t Loader_DeclareProc(const char *module, uint32_t module_count, const char *name,
                            uint32_t name_count, address_t procedure, address_t signalling)
{
    uint32_t module_length;
    uint32_t name_length;
    struct loader_module *found;

    if (!measure_name(&module_length, module, module_count) ||
        !measure_name(&name_length, name, name_count)) {
        return LOADER_ERROR(LOADER_BAD_NAME);
    }
    result_t result = find_or_add_module(&found, module, module_length);
    if (result < 0) {
        return result;
    }
    return add_procedure(found, name, name_length, procedure, signalling);
}

/* Acorn: 0374F */
void Loader_XDeclareData(const char *module, uint32_t module_count, const char *name,
                         uint32_t name_count, uint32_t value)
{
    result_t result = Loader_DeclareData(module, module_count, name, name_count, value);

    if (result < 0) {
        Handler_SystemSignal(result, DATA_ARGUMENTS);
    }
}

/* Acorn: 037F4 */
void Loader_XDeclareProc(const char *module, uint32_t module_count, const char *name,
                         uint32_t name_count, address_t procedure, address_t signalling)
{
    result_t result =
        Loader_DeclareProc(module, module_count, name, name_count, procedure, signalling);

    if (result < 0) {
        Handler_SystemSignal(result, PROC_ARGUMENTS);
    }
}

/* Panos can't start without this. Acorn: 035C2 */
static void panos_data_fails(const char *cause, uint32_t count)
{
    static const char procedure[] = "Loader (DeclarePANOSData)";

    Debug_InitialisationFails(procedure, sizeof procedure - 1, cause, count);
}

/* Gives a variable of Panos a name, in one of Panos's own modules. The name of this is ours.

   DIFFERENT: if Panos's modules aren't known, there is nothing to run programs that could use the
   name, so this does nothing. Acorn: 035D9 */
void Loader_DeclarePanosData(const char *module, uint32_t module_count, const char *name,
                             uint32_t name_count, void *data)
{
    static const char bad_name[] = "bad name";
    static const char no_module[] = "module not found";
    static const char no_room[] = "no room for symbol";
    uint32_t module_length;
    uint32_t name_length;
    struct loader_name wanted;

    if (loader_panos_modules == NIL) {
        return;
    }
    if (!measure_name(&module_length, module, module_count) ||
        !measure_name(&name_length, name, name_count)) {
        panos_data_fails(bad_name, sizeof bad_name - 1);
        return;
    }
    (void)loader_make_name(&wanted, module, module_length);
    struct loader_module *found = loader_find_module(loader_panos_modules, &wanted);
    if (!found) {
        panos_data_fails(no_module, sizeof no_module - 1);
        return;
    }
    if (add_data(found, name, name_length, ADDRESS_OF(data), true) < 0) {
        panos_data_fails(no_room, sizeof no_room - 1);
    }
}

/* ---- Forgetting ----
   In each of these, "link" is the word that has the address of the next record. */

/* Acorn: 046BE */
static void forget_data(address_t *link, address_t program)
{
    while (*link != NIL) {
        const address_t address = *link;
        struct loader_data *data = AT(address);

        if (data->program == program) {
            *link = data->next;
            (void)Store_SystemDeallocate(address);
        } else {
            link = &data->next;
        }
    }
}

/* Acorn: 046E9 */
static void forget_procedures(address_t *link, address_t program)
{
    while (*link != NIL) {
        const address_t address = *link;
        struct loader_procedure *procedure = AT(address);

        if (procedure->program == program) {
            *link = procedure->next;
            (void)Store_SystemDeallocate(address);
        } else {
            link = &procedure->next;
        }
    }
}

/* Forgets all that a program has declared. A module goes too, when there is nothing left in it.
   Acorn: 0467D */
void loader_forget_names(address_t program)
{
    address_t *link = &loader_program_modules;

    while (*link != NIL) {
        const address_t address = *link;
        struct loader_module *module = AT(address);

        forget_data(&module->data, program);
        forget_procedures(&module->procedures, program);
        if (module->data == NIL && module->procedures == NIL) {
            *link = module->next;
            (void)Store_SystemDeallocate(address);
        } else {
            link = &module->next;
        }
    }
}
