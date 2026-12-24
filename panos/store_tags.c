/* Store: tags and environments. From Panos 1.40, module 11.

   Every block in use has a tag, so that a program can give back a group of blocks at once. It also
   has the number of the environment that it was allocated in. Each program that is called from
   another has an environment of its own, and its blocks go when it ends. */
#include "store_private.h"

enum {
    HIGHEST_ENVIRONMENT = INFO_ENVIRONMENT_MASK,
    HIGHEST_TAG = 0x1FFFF, /* 17 bits */
};

static uint32_t highest_system_tag;

/* ---- Giving back many blocks ---- */

/* Which blocks to give back. */
struct selection {
    bool all; /* every block. If this is false, the next two decide */
    uint32_t tag;
    bool system;
};

/* Is this block of the current environment one of them? */
static bool is_selected(address_t block, const struct selection *selection)
{
    if (store_block_environment(block) != store_environment) {
        return false;
    }
    return selection->all || (store_block_tag(block) == selection->tag &&
                              store_is_system(block) == selection->system);
}

/* Gives back all the blocks of the current environment that are selected. Acorn: 024F2, 0257C */
static void deallocate_selected(const struct selection *selection)
{
    struct place place = {store_first_block, NIL, FREE_LIST};

    while (place.block != NIL) {
        address_t block = place.block;

        if (store_is_used(block) && is_selected(block, selection)) {
            block = store_release(&place);
        }
        if (!store_is_used(block)) {
            place.free_before = block;
        }
        place.before = block;
        place.block = store_header(block)->next;
    }
}

/* ---- Tags ---- */

/* Gives back the blocks with a tag. Tag 0 is for blocks without one, so it does nothing.
   FAULT: it compares a system tag with the highest tag of a program. Acorn: 024F2 */
static result_t deallocate_group(uint32_t tag, bool system)
{
    struct selection selection = {false, tag, system};

    if (tag > store_highest_tag) {
        return store_error(STORE_BAD_TAG);
    }
    if (tag != 0) {
        deallocate_selected(&selection);
    }
    return 0;
}

/* Acorn: 0256E */
result_t Store_DeallocateGroup(uint32_t tag)
{
    return deallocate_group(tag, false);
}

/* Returns the next tag that isn't in use. */
static result_t new_tag(uint32_t *highest)
{
    if (*highest >= HIGHEST_TAG) {
        return store_error(STORE_TOO_MANY_TAGS);
    }
    ++*highest;
    return (result_t)*highest;
}

/* Gives back the blocks with a tag. The tag can be used again only if it was the newest. */
static result_t return_tag(uint32_t tag, bool system, uint32_t *highest)
{
    result_t result = deallocate_group(tag, system);

    if (tag == *highest && tag != 0) {
        --*highest;
    }
    return result;
}

/* Acorn: 01E98 */
result_t Store_GetNewTag(void)
{
    return new_tag(&store_highest_tag);
}

/* Acorn: 01EB4 */
result_t Store_ReturnTag(uint32_t tag)
{
    return return_tag(tag, false, &store_highest_tag);
}

/* The name is ours. Acorn: 01E5E */
result_t Store_GetNewSystemTag(void)
{
    return new_tag(&highest_system_tag);
}

/* The name is ours. Acorn: 01E7A */
result_t Store_ReturnSystemTag(uint32_t tag)
{
    return return_tag(tag, true, &highest_system_tag);
}

/* ---- Environments ---- */

/* Begins an environment, for a program that is about to run. Acorn: 01DD7 */
result_t Store_PushEnvironment(void)
{
    if (store_environment >= HIGHEST_ENVIRONMENT) {
        return store_error(STORE_TOO_MANY_ENVIRONMENTS);
    }
    store_environment++;
    return 0;
}

/* Gives back every block of the current environment, and returns to the one before.
   Acorn: 01DF2 */
void Store_PopEnvironment(void)
{
    struct selection everything = {true, 0, false};

    if (store_environment == 0) {
        Debug_Panic(TEXT("Store.PopEnvironment fails"));
        return;
    }
    deallocate_selected(&everything);
    store_environment--;
}
