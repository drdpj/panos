/* Handler: what modules say about themselves. From Panos 1.40, module 32.

   Before the first word of a module's link table there can be three more:
     -1   its condition handler, or 0
     -2   the address of a description, or 0
     -3   a word that says whether the module has been described, if there is no description. If
          there is one, that word is in it. */
#include "handler_private.h"
#include "machine.h"

/* A module's description. */
struct description {
    uint32_t parts; /* which of the others are there */
    uint32_t described;
    address_t name; /* a byte with the length, and then the name */
    uint32_t unused;
    address_t sections; /* the address of the address of a record. Its third word is where the
                           module's code begins */
};

enum {
    HAS_NAME = 1u << 0,
    HAS_SECTIONS = 1u << 1,
};

/* The word at some place before a module's links. */
static address_t *word_before_links(const struct module *module, uint32_t place)
{
    return AT(module->links - (place * (uint32_t)sizeof(address_t)));
}

/* Returns null if there is none. Acorn: 0C854 */
static struct description *description_of(const struct module *module)
{
    address_t description = *word_before_links(module, 2);

    return description != 0 ? AT(description) : 0;
}

/* Finds the word that is set after a module has been described. Acorn: 0C8D4 */
address_t *Handler_ModuleDescribed(const struct module *module)
{
    struct description *description = description_of(module);

    return description ? &description->described : word_before_links(module, 3);
}

/* Acorn: 0C8F6 */
static void forget_described(uint32_t number, void *argument)
{
    const struct module *module = program_runner->module(number);

    (void)argument;
    if (module) {
        *Handler_ModuleDescribed(module) = 0;
    }
}

/* Clears those words of all modules. Acorn: 0CD7A */
void Handler_ForgetDescribed(void)
{
    Loader_ForEachModule(forget_described, 0);
}

/* Finds the condition handler of the module that a place is in. Returns NIL if it has none, or if
   what it has can't be a procedure. Acorn: 0C87E */
address_t Handler_ConditionHandlerOf(const struct environment *place)
{
    const struct module *module = program_runner->module(place->module);

    if (!module) {
        return NIL;
    }
    address_t handler = *word_before_links(module, 1);
    uint32_t its_module = handler & 0xFFFF; /* a procedure's address has its module here */
    if (handler == 0 || (its_module != place->module && !program_runner->module(its_module))) {
        return NIL;
    }
    return handler;
}

/* Declares the condition handler of a module. The original finds the module from the call itself.
   Acorn: 0D107, 0D137 */
result_t Handler_DeclareConditionHandler(address_t handler, uint32_t module)
{
    const struct module *found = program_runner->module(module);

    if (!found) {
        return Handler_Error(HANDLER_BAD_MODULE);
    }
    *word_before_links(found, 1) = handler;
    return 0;
}

/* ---- Describing a place ---- */

static void write_module(uint32_t number, const struct description *description)
{
    ERROR_OUTPUT(" in module ");
    if (description && (description->parts & HAS_NAME) != 0) {
        const uint8_t *name = AT(description->name);

        if (name[0] != 0) {
            ErrorOutput_Text((const char *)name + 1, name[0]);
            return;
        }
    }
    ErrorOutput_Number(number, 4);
}

static address_t start_of_code(const struct module *module, const struct description *description)
{
    if (description && (description->parts & HAS_SECTIONS) != 0) {
        const address_t *section = AT(*(const address_t *)AT(description->sections));

        return section[2];
    }
    return module->code;
}

/* Writes a line of the list of calls. "depth" is 0 for the first. Acorn: 0CD8D */
void Handler_DescribeFrame(uint32_t depth, const struct environment *place)
{
    const struct module *module = program_runner->module(place->module);

    if (!ErrorOutput_Start()) {
        return;
    }
    if (depth == 0) {
        ERROR_OUTPUT("Executing at ");
    } else {
        ERROR_OUTPUT("Called from ");
    }
    ERROR_OUTPUT("PC: ");
    ErrorOutput_Number(place->pc, 6);
    if (!module) {
        ERROR_OUTPUT(", MOD: ");
        ErrorOutput_Number(place->module, 4);
        ERROR_OUTPUT(" (invalid)");
    } else {
        const struct description *description = description_of(module);
        address_t start = start_of_code(module, description);

        write_module(place->module, description);
        if (start <= place->pc) {
            ERROR_OUTPUT(" (offset ");
            ErrorOutput_Number(place->pc - start, 6);
            ErrorOutput_Char(')');
        }
    }
    ErrorOutput_Line();
}
