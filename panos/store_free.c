/* Store: giving back blocks, and parts of blocks. From Panos 1.40, module 11.
   store_private.h explains how the heap is laid out. */
#include "store_private.h"

/* ---- Finding a block ---- */

/* Finds the last free block before an address, or FREE_LIST if there is none. */
static address_t find_free_before(address_t block)
{
    address_t found = FREE_LIST;
    address_t free = store_header(FREE_LIST)->info;

    while (store_header(free)->next != NIL && free < block) {
        found = free;
        free = store_header(free)->info;
    }
    return found;
}

/* Finds the block whose contents are at an address. Returns false if there is none, or if it is
   free, or if it belongs to a program and not to Panos, or the other way about. Acorn: 02372 */
static bool find_block(address_t address, bool system, struct place *place)
{
    place->block = address - HEADER_SIZE;
    if (place->block % 4 != 0) {
        return false;
    }

    /* Begin at the free block before it, to save going through the whole heap. */
    address_t block = store_first_block;
    place->before = NIL;
    place->free_before = find_free_before(place->block);
    if (place->free_before != FREE_LIST) {
        place->before = place->free_before;
        block = store_header(place->before)->next;
    }
    while (block != place->block) {
        if (block == NIL) {
            return false;
        }
        store_check_order(block);
        place->before = block;
        block = store_header(block)->next;
    }
    return store_is_used(block) && store_is_system(block) == system;
}

/* ---- Giving back a block ---- */

/* Makes a block free, and joins it to the block on each side if that is free too. Returns the free
   block that it became part of. Acorn: 0241C */
address_t store_release(const struct place *place)
{
    struct header *header = store_header(place->block);
    address_t next = header->next;
    address_t next_free = store_header(place->free_before)->info;
    address_t released = place->block;

    if (!store_is_used(next)) {
        next_free = store_header(next)->info;
        header->next = store_header(next)->next;
    }
    if (place->free_before == place->before) {
        released = place->before;
        store_header(released)->next = header->next;
    } else {
        store_header(place->free_before)->info = released;
    }
    store_header(released)->info = next_free;
    if (store_header(released)->next == NIL) {
        Store_CurrentHeapEnd = released + HEADER_SIZE;
    }
    return released;
}

/* Gives back a block of the heap, or a place for a module table, which is below it.
   Acorn: 0246D */
static result_t deallocate(address_t address, bool system)
{
    struct place place;

    if (address <= store_first_block) {
        return store_modules_deallocate(address, system);
    }
    if (!find_block(address, system, &place)) {
        return store_error(STORE_NOT_ALLOCATED);
    }
    store_release(&place);
    return 0;
}

/* Acorn: 024AF */
result_t Store_Deallocate(address_t address)
{
    return deallocate(address, false);
}

/* Gives back a block that belongs to Panos. If it can't, Panos stops. Acorn: 024BD */
result_t Store_SystemDeallocate(address_t address)
{
    result_t result = deallocate(address, true);

    if (result < 0) {
        Store_DescribeUsedChain();
        Debug_WriteS(TEXT("Failing address = "));
        Debug_WriteHex(address, 8);
        Debug_Writeln();
        Debug_Panic(TEXT("Store.SystemDeallocate fails"));
    }
    return result;
}

/* ---- Giving back part of a block ---- */

/* Finds the block at an address, and checks that "split" is a whole word inside it.
   Acorn: 025C7 */
static result_t find_split(address_t address, address_t split, bool system, struct place *place)
{
    if (address <= store_first_block) {
        return store_error(STORE_NOT_IN_HEAP);
    }
    if (!find_block(address, system, place)) {
        return store_error(STORE_NOT_ALLOCATED);
    }
    if (split < address || split > store_header(place->block)->next || split % 4 != 0) {
        return store_error(STORE_BAD_SPLIT);
    }
    return 0;
}

/* Moves the start of a free block down to "split", to give it the end of the used block before it.

   FAULT: the free block before it should be told where this one has gone, in "info". The original
   sets its "next" instead. So any used blocks between the two drop out of the heap, and their
   store can be allocated again while it is in use. The free chain keeps the old address. */
static void extend_free_down(const struct place *place, address_t split)
{
    struct header moved = *store_header(store_header(place->block)->next);

    *store_header(split) = moved; /* the two places may overlap */
    store_header(place->free_before)->next = split;
    store_header(place->block)->next = split;
    if (moved.next == NIL) {
        Store_CurrentHeapEnd = split + HEADER_SIZE;
    }
}

/* Gives back the end of a block, from "split". If that is too small to be a block, and the next
   block is in use, nothing changes, but it is not an error. Acorn: 02616 */
static result_t deallocate_top(address_t address, address_t split, bool system)
{
    struct place place = {NIL, NIL, FREE_LIST};
    result_t result = find_split(address, split, system, &place);

    if (result < 0) {
        return result;
    }
    if (split == address) {
        return store_error(STORE_NO_LENGTH);
    }

    address_t next = store_header(place.block)->next;
    if (next > split + SMALLEST_REMAINDER) {
        /* Make a block of the end, and give that back. */
        store_header(split)->next = next;
        store_header(place.block)->next = split;
        place.before = place.block;
        place.block = split;
        store_release(&place);
    } else if (!store_is_used(next)) {
        extend_free_down(&place, split);
    }
    return 0;
}

/* Gives back the start of a block, up to "split", which is then the address of its contents. If
   the start is too small to be a block, the block before gets it. Acorn: 02701 */
static result_t deallocate_bottom(address_t address, address_t split, bool system)
{
    struct place place = {NIL, NIL, FREE_LIST};
    result_t result = find_split(address, split, system, &place);

    if (result < 0) {
        return result;
    }
    if (split >= store_header(place.block)->next) {
        return store_error(STORE_NO_LENGTH);
    }
    if (place.before == NIL) {
        /* The first block holds the map of the space for module tables. */
        Debug_Panic(TEXT("Store: Who's splitting the bitmap?"));
        return -1;
    }

    address_t moved_to = split - HEADER_SIZE;
    struct header moved = *store_header(place.block);
    *store_header(moved_to) = moved; /* the two places may overlap */
    if (store_is_used(place.before) && address < split - SMALLEST_REMAINDER) {
        store_header(place.block)->next = moved_to;
        store_release(&place);
    } else {
        store_header(place.before)->next = moved_to;
    }
    return 0;
}

/* Acorn: 026C9 */
result_t Store_DeallocateTop(address_t address, address_t split)
{
    return deallocate_top(address, split, false);
}

/* Acorn: 027BE */
result_t Store_DeallocateBottom(address_t address, address_t split)
{
    return deallocate_bottom(address, split, false);
}

/* Gives back the end of a block that belongs to Panos. "split" need not be a whole word: a word
   that is partly in use is kept. If it can't, Panos stops. Acorn: 026DA */
void Store_SystemDeallocateTop(address_t address, address_t split)
{
    split = (split + 3) & ~3u;
    if (deallocate_top(address, split, true) < 0) {
        Debug_Panic(TEXT("Store.SystemDeallocateTop fails"));
    }
}

/* The same, for the start of a block. Acorn: 027CF */
void Store_SystemDeallocateBottom(address_t address, address_t split)
{
    split &= ~3u;
    if (split != address && deallocate_bottom(address, split, true) < 0) {
        Debug_Panic(TEXT("Store.SystemDeallocateBottom fails"));
    }
}
