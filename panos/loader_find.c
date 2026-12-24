/* Loader: finding things by their names. From Panos 1.40, module 19 (03428 to 03AA5).

   A program's modules are looked in first, and then Panos's. So a program can put something of its
   own in place of a procedure of Panos, for the programs that it runs. */
#include "loader_private.h"
#include "machine.h"

address_t loader_panos_modules = NIL;

/* Makes a name of a text. Returns false if it is too long to be one. Acorn: 0346A */
bool loader_make_name(struct loader_name *name, const char *text, uint32_t count)
{
    if (count > LONGEST_NAME) {
        return false;
    }
    name->length = (uint8_t)count;
    for (uint32_t i = 0; i < count; i++) {
        name->text[i] = text[i];
    }
    return true;
}

/* Is a name in a list the same as this text? Acorn: 0BDFD */
static bool is_named(address_t name, const char *text, uint32_t length)
{
    const struct loader_name *found = AT(name);

    if (found->length != length) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (found->text[i] != text[i]) {
            return false;
        }
    }
    return true;
}

/* Returns null if there is no such module in the list. Acorn: 03428 */
struct loader_module *loader_find_module(address_t list, const struct loader_name *name)
{
    while (list != NIL) {
        struct loader_module *module = AT(list);

        if (is_named(module->name, name->text, name->length)) {
            return module;
        }
        list = module->next;
    }
    return 0;
}

/* Makes an error that says which name it is about. Acorn: 033C0 */
static result_t name_error(uint32_t code, const struct loader_name *name)
{
    char text[LONGEST_NAME + 1];

    for (uint32_t i = 0; i < name->length; i++) {
        text[i] = name->text[i];
    }
    text[name->length] = 0;
    return Error_SetErrorInformation(LOADER_ERROR(code), text, sizeof text);
}

/* ---- In one module ---- */

/* Each of these looks for something in a module. It returns false if it isn't there. */
typedef bool (*finder_t)(uint32_t *value, const struct loader_module *module,
                         const struct loader_name *name);

/* FAULT: a name that begins with X is always taken for the one that signals its errors. So a
   procedure whose own name begins with X can only be found with another X in front, and it needs
   to have been declared with one that signals. Acorn: 0381B */
static bool find_procedure(uint32_t *procedure, const struct loader_module *module,
                           const struct loader_name *name)
{
    const uint32_t before = name->length > 0 && name->text[0] == 'X' ? 1 : 0;
    address_t next = module->procedures;

    while (next != NIL) {
        const struct loader_procedure *found = AT(next);

        if (is_named(found->name, name->text + before, name->length - before)) {
            uint32_t address = before == 1 ? found->signalling : found->procedure;

            if (address == 0) {
                return false;
            }
            *procedure = address;
            return true;
        }
        next = found->next;
    }
    return false;
}

/* The place in memory where a procedure begins. Its address has the number of its module in the
   lower half, and in the upper half how far it is from the start of the module's code.

   DIFFERENT: the original uses the wrong register, so it doesn't look at the module. It adds the
   word that is 8 bytes after the upper half, taken as an address, which is one of Pandora's.
   Acorn: 03997 */
static address_t code_address(address_t procedure)
{
    const struct module *module = program_runner->module(procedure & 0xFFFF);

    return module ? module->code + (procedure >> 16) : NIL;
}

/* If the name is a procedure's, the value is where its code begins. Acorn: 039B4 */
static bool find_data(uint32_t *value, const struct loader_module *module,
                      const struct loader_name *name)
{
    address_t next = module->data;
    address_t procedure;

    while (next != NIL) {
        const struct loader_data *found = AT(next);

        if (is_named(found->name, name->text, name->length)) {
            *value = found->value;
            return true;
        }
        next = found->next;
    }
    if (!find_procedure(&procedure, module, name)) {
        return false;
    }
    *value = code_address(procedure);
    return true;
}

/* ---- In all of them ---- */

/* A module of a program and one of Panos can have the same name. Then both are looked in.
   Acorn: 038B9, 03A1A */
static result_t find(uint32_t *value, const struct loader_name *module,
                     const struct loader_name *name, finder_t finder, uint32_t error)
{
    const struct loader_module *of_program = loader_find_module(loader_program_modules, module);

    if (of_program && finder(value, of_program, name)) {
        return 0;
    }
    const struct loader_module *of_panos = loader_find_module(loader_panos_modules, module);
    if (of_panos && finder(value, of_panos, name)) {
        return 0;
    }
    if (of_program || of_panos) {
        return name_error(error, name);
    }
    return name_error(LOADER_NO_MODULE, module);
}

result_t loader_find_procedure(address_t *procedure, const struct loader_name *module,
                               const struct loader_name *name)
{
    return find(procedure, module, name, find_procedure, LOADER_NO_PROCEDURE);
}

result_t loader_find_data(uint32_t *value, const struct loader_name *module,
                          const struct loader_name *name)
{
    return find(value, module, name, find_data, LOADER_NO_DATA);
}

/* Nothing in 1.4 uses this, so its name is ours.

   DIFFERENT: the original doesn't look whether the names fit in its buffers. Acorn: 03944 */
result_t Loader_FindProcedure(const char *module, uint32_t module_count, const char *name,
                              uint32_t name_count, address_t *procedure)
{
    struct loader_name module_name;
    struct loader_name its_name;

    if (!loader_make_name(&module_name, module, String_LengthC(module, module_count)) ||
        !loader_make_name(&its_name, name, String_LengthC(name, name_count))) {
        return LOADER_ERROR(LOADER_BAD_NAME);
    }
    return loader_find_procedure(procedure, &module_name, &its_name);
}
