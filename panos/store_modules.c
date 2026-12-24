/* Store: the space for module tables. From Panos 1.40, module 11.

   Every module in memory needs an entry of 16 bytes in the 32016's module table, which can only be
   in the first 64 KB of memory. So these have a space of their own, below the heap. A map, which
   is the first block of the heap, has one bit for each entry. */
#include "store_private.h"

enum {
    ENTRY_SIZE = 16,
    BITS_IN_WORD = 32,
};

static address_t entries_base;
static uint32_t entry_count;
static uint32_t first_free_entry; /* or entry_count, if all are in use */
static uint32_t *map;

/* ---- The map ---- */

static bool entry_is_used(uint32_t entry)
{
    return (map[entry / BITS_IN_WORD] >> (entry % BITS_IN_WORD) & 1u) != 0;
}

/* The entry after a used one. It passes over 32 at once if the map shows that all are in use.
   Acorn: 028B0 */
static uint32_t after_used(uint32_t entry)
{
    if (entry % BITS_IN_WORD == 0 && map[entry / BITS_IN_WORD] == 0xFFFFFFFFu) {
        return entry + BITS_IN_WORD;
    }
    return entry + 1;
}

/* The first free entry at or after this one, or entry_count. Acorn: 028E6 */
static uint32_t find_free_entry(uint32_t entry)
{
    while (entry < entry_count) {
        if (!entry_is_used(entry)) {
            return entry;
        }
        entry = after_used(entry);
    }
    return entry_count;
}

/* ---- Allocating ---- */

/* Allocates an entry, and returns its size. Acorn: 022E4, 02918 */
result_t Store_SystemAllocateModule(address_t *address)
{
    uint32_t entry = first_free_entry;

    if (entry >= entry_count) {
        return store_error(STORE_NO_MODULE_SPACE);
    }
    map[entry / BITS_IN_WORD] |= 1u << (entry % BITS_IN_WORD);
    first_free_entry = find_free_entry(entry + 1);
    *address = entries_base + (entry * ENTRY_SIZE);
    return ENTRY_SIZE;
}

/* Is there an entry at exactly this address? If so, sets *entry to its number. Acorn: 0295C */
static bool find_entry(address_t address, uint32_t *entry)
{
    if (address < entries_base || (address - entries_base) % ENTRY_SIZE != 0) {
        return false;
    }
    *entry = (address - entries_base) / ENTRY_SIZE;
    return *entry < entry_count;
}

/* Gives back an entry. Only Panos can do that. Acorn: 0299F */
result_t store_modules_deallocate(address_t address, bool system)
{
    uint32_t entry;

    if (!system || !find_entry(address, &entry) || !entry_is_used(entry)) {
        return store_error(STORE_NOT_ALLOCATED);
    }
    map[entry / BITS_IN_WORD] &= ~(1u << (entry % BITS_IN_WORD));
    if (entry < first_free_entry) {
        first_free_entry = entry;
    }
    return 0;
}

/* ---- Finding out about it ---- */

/* The entry after a run of entries that are all used, or all free. */
static uint32_t end_of_run(uint32_t entry)
{
    bool used = entry_is_used(entry);

    do {
        entry++;
    } while (entry < entry_count && entry_is_used(entry) == used);
    return entry;
}

/* Finds how many bytes are free, and how many are in the largest free space. Acorn: 02A0C */
void store_modules_measure(uint32_t *free, uint32_t *largest)
{
    uint32_t entry = first_free_entry;

    *free = 0;
    *largest = 0;
    while (entry < entry_count) {
        uint32_t end = end_of_run(entry);

        if (!entry_is_used(entry)) {
            uint32_t size = (end - entry) * ENTRY_SIZE;

            *free += size;
            if (size > *largest) {
                *largest = size;
            }
        }
        entry = end;
    }
}

/* Writes a line about each run of used or free entries. Acorn: 02AA1, 02A65 */
void store_modules_describe(void)
{
    uint32_t entry = 0;

    Debug_WriteS(TEXT("Module Table:*N"));
    while (entry < entry_count) {
        uint32_t end = end_of_run(entry);

        Debug_WriteS(TEXT("Base="));
        Debug_WriteHex(entries_base + (entry * ENTRY_SIZE), 6);
        Debug_WriteS(TEXT(" Length="));
        Debug_WriteHex((end - entry) * ENTRY_SIZE, 6);
        if (entry_is_used(entry)) {
            Debug_WriteS(TEXT(" Used*N"));
        } else {
            Debug_WriteS(TEXT(" Free*N"));
        }
        entry = end;
    }
}

/* ---- Starting ---- */

/* Makes the map, with every entry free. The heap must be ready. If there is no room, Panos stops.
   Acorn: 02B28 */
void store_modules_initialise(address_t base, address_t end)
{
    address_t map_address;

    entries_base = base;
    entry_count = (end - base) / ENTRY_SIZE;
    if (entry_count == 0) {
        Debug_InitialisationFails(TEXT("Store"), TEXT("no space for module table"));
        return;
    }

    uint32_t words = (entry_count + BITS_IN_WORD - 1) / BITS_IN_WORD;
    if (Store_SystemAllocate(&map_address, (int32_t)(words * sizeof *map)) < 0) {
        Debug_InitialisationFails(TEXT("Store"), TEXT("can't allocate module table bitmap"));
        return;
    }
    map = AT(map_address);
    for (uint32_t i = 0; i < words; i++) {
        map[i] = 0;
    }
    first_free_entry = 0;
}
