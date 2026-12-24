/* The module that the prompt's commands are in, for Handler. Programs in 32016 code have modules of
   their own. */
#include "../programs/running.h"
#include "programs.h"

enum {
    WORDS_BEFORE_LINKS = 3,
};

/* handler_modules.c says what these are. */
static const uint8_t module_name[] = "\6Prompt";

static struct {
    uint32_t parts;
    uint32_t described;
    address_t name;
    uint32_t unused[2];
} description = {.parts = 1};

static address_t links[WORDS_BEFORE_LINKS + 1];
static struct module module;

const struct module *programs_module(uint32_t number)
{
    return number == PROGRAMS_MODULE ? &module : running_module(number);
}

bool programs_is_address(address_t address)
{
    return address != 0;
}

/* The code of the commands is somewhere after this procedure. */
void programs_start_module(void)
{
    description.name = ADDRESS_OF(module_name);
    links[1] = ADDRESS_OF(&description);
    module.data = ADDRESS_OF(&module);
    module.links = ADDRESS_OF(&links[WORDS_BEFORE_LINKS]);
    module.code = ADDRESS_OF(programs_start_module);
}
