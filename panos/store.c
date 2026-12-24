/* Store: the heap. From Panos 1.40, module 11 (01CF0 to 02BCF).
   store_private.h explains how the heap is laid out, and what the other files do. */
#include "loader.h"
#include "store_private.h"

enum {
    /* Bytes that the heap leaves free below the stack. */
    ROOM_FOR_STACK = 0x2000,
};

address_t Store_CurrentHeapEnd;

address_t store_first_block;
uint32_t store_environment;
uint32_t store_highest_tag;
address_t store_top;

static struct header free_list; /* only its "info" matters */
static uint32_t store_tag;      /* the tag that Allocate gives to blocks */

/* A program can set an end for the heap. Without one, the heap can grow until it nears the
   stack. */
static bool heap_end_is_set;
static address_t heap_end;

/* ---- Blocks ---- */

/* The header of a block, or the one that begins the free chain. */
struct header *store_header(address_t block)
{
    return block == FREE_LIST ? &free_list : AT(block);
}

/* Acorn: 01D3F */
bool store_is_used(address_t block)
{
    return (store_header(block)->info & INFO_USED) != 0;
}

/* Acorn: 01D70 */
bool store_is_system(address_t block)
{
    return (store_header(block)->info & INFO_SYSTEM) != 0;
}

/* Acorn: 01DC5 */
uint32_t store_block_environment(address_t block)
{
    return store_header(block)->info >> INFO_ENVIRONMENT_SHIFT & INFO_ENVIRONMENT_MASK;
}

/* Acorn: 01D9B */
uint32_t store_block_tag(address_t block)
{
    return store_header(block)->info >> INFO_TAG_SHIFT;
}

/* Acorn: 01D0D */
result_t store_error(uint32_t code)
{
    return PANOS_ERROR(FACILITY_STORE, code);
}

/* ---- Allocating ---- */

/* Can the last block give up this many bytes and still stay below the limit? Acorn: 01F0A */
static bool has_room_to_grow(address_t block, uint32_t size)
{
    address_t end = block + size + HEADER_SIZE;

    if (heap_end_is_set) {
        return end <= heap_end;
    }
    return end + ROOM_FOR_STACK < Machine_StackPointer();
}

/* The bytes that a free block has for its contents. The last one reaches the top of the heap. */
static uint32_t available_in(address_t block)
{
    address_t next = store_header(block)->next;

    return (next == NIL ? store_top : next) - block - HEADER_SIZE;
}

/* Finds the first free block that is large enough. Returns false if there is none. */
static bool find_free(uint32_t size, struct place *place)
{
    place->free_before = FREE_LIST;
    place->block = free_list.info;
    for (;;) {
        store_check_order(place->block);
        if (store_is_used(place->block)) {
            store_corrupted();
        }
        if (size <= available_in(place->block)) {
            return true;
        }
        if (store_header(place->block)->next == NIL) {
            return false;
        }
        place->free_before = place->block;
        place->block = store_header(place->block)->info;
    }
}

/* Takes a block out of the free chain, for "size" bytes of contents. What is left over becomes a
   free block, unless it is too small. Returns the size that the block now has. */
static uint32_t take_from_free(const struct place *place, uint32_t size)
{
    struct header *header = store_header(place->block);
    uint32_t available = available_in(place->block);

    /* The last block always leaves another, as there must be a free block at the end. */
    if (header->next != NIL && available - size < SMALLEST_REMAINDER) {
        store_header(place->free_before)->info = header->info;
        return available;
    }

    address_t rest = place->block + HEADER_SIZE + size;
    *store_header(rest) = *header;
    if (header->next == NIL) {
        Store_CurrentHeapEnd = rest + HEADER_SIZE;
    }
    header->next = rest;
    store_header(place->free_before)->info = rest;
    return size;
}

/* Allocates a block with the given fields in its header. Sets *address to its contents, and
   returns its size, which may be more than was asked for. Acorn: 0218B */
static result_t allocate(address_t *address, uint32_t size, bool system, uint32_t tag,
                         uint32_t environment)
{
    struct place place;

    if (size == 0) {
        return store_error(STORE_NO_LENGTH);
    }
    size = (size + 3) & ~3u;
    if (!find_free(size, &place)) {
        return store_error(STORE_FULL);
    }
    if (store_header(place.block)->next == NIL && !has_room_to_grow(place.block, size)) {
        return store_error(STORE_FULL);
    }

    uint32_t allocated = take_from_free(&place, size);
    store_header(place.block)->info =
        INFO_USED | (system ? INFO_SYSTEM : 0) |
        (environment & INFO_ENVIRONMENT_MASK) << INFO_ENVIRONMENT_SHIFT | tag << INFO_TAG_SHIFT;
    *address = place.block + HEADER_SIZE;
    return (result_t)allocated;
}

/* The bytes to allocate for a size that a program gave. A negative size asks for that many or, if
   no free block has them, for as many as the largest has. Acorn: 022B3 */
static uint32_t size_wanted(int32_t size)
{
    if (size >= 0) {
        return (uint32_t)size;
    }

    uint32_t most = 0u - (uint32_t)size;
    uint32_t free;
    uint32_t largest;
    store_measure(&free, &largest);
    return most > largest ? largest : most;
}

/* Allocates a block for a program, with the tag from SetStoreTag. Acorn: 0233E */
result_t Store_Allocate(address_t *address, int32_t size)
{
    return allocate(address, size_wanted(size), false, store_tag, store_environment);
}

/* Acorn: 0235A */
result_t Store_AllocateWithTag(address_t *address, uint32_t size, uint32_t tag)
{
    return allocate(address, size, false, tag, store_environment);
}

/* Allocates a block for Panos that stays when programs end. Acorn: 022F1 */
result_t Store_SystemAllocate(address_t *address, int32_t size)
{
    return allocate(address, size_wanted(size), true, 0, 0);
}

/* Allocates a block for Panos that goes when the current program ends. The name is ours.
   Acorn: 0230B */
result_t Store_SystemAllocateHere(address_t *address, int32_t size)
{
    return allocate(address, size_wanted(size), true, 0, store_environment);
}

/* The same, with a tag. The name is ours. Acorn: 02326 */
result_t Store_SystemAllocateWithTag(address_t *address, uint32_t size, uint32_t tag)
{
    return allocate(address, size, true, tag, store_environment);
}

/* Sets the tag for later calls of Allocate, and returns the old one. Acorn: 01ED2 */
result_t Store_SetStoreTag(uint32_t tag)
{
    uint32_t old_tag = store_tag;

    if (tag > store_highest_tag) {
        return store_error(STORE_BAD_TAG);
    }
    store_tag = tag;
    return (result_t)old_tag;
}

/* ---- The end of the heap ---- */

/* Sets the address that the heap must not pass. Acorn: 01EEE */
result_t Store_SetHeapEnd(address_t end)
{
    heap_end_is_set = true;
    heap_end = end;
    return 0;
}

/* Lets the heap grow until it nears the stack. Acorn: 01EFE */
result_t Store_ResetHeapEnd(void)
{
    heap_end_is_set = false;
    return 0;
}

/* ---- Starting ---- */

/* Makes one free block of the whole heap. */
static void start_heap(address_t base, address_t top)
{
    store_first_block = base;
    store_header(base)->next = NIL;
    store_header(base)->info = 0;
    free_list.info = base;
    store_top = top;
    Store_CurrentHeapEnd = base + HEADER_SIZE;
    heap_end_is_set = false;
    heap_end = base;
    store_highest_tag = 0;
    store_tag = 0;
    store_environment = 0;
}

/* Starts the heap, and the space for module tables. If the addresses aren't in order, or the heap
   has no room, Panos stops.
   FAULT: this does not reset the highest system tag. Panos only calls it once. Acorn: 027FC */
void Store_Initialise(address_t modules_base, address_t modules_end, address_t heap_base,
                      address_t heap_top_wanted)
{
    modules_base = (modules_base + 15) & ~15u;
    modules_end &= ~15u;
    heap_base = (heap_base + 3) & ~3u;
    heap_top_wanted &= ~3u;
    if (modules_base >= modules_end || modules_end > heap_base || heap_base >= heap_top_wanted) {
        Debug_InitialisationFails(TEXT("Store"), TEXT("Bad arguments to Initialise"));
        return;
    }
    start_heap(heap_base, heap_top_wanted);
    store_modules_initialise(modules_base, modules_end);
    Loader_DeclarePanosData(TEXT("Store"), TEXT("CurrentHeapEnd"), &Store_CurrentHeapEnd);
}
