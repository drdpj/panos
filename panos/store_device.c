/* The device "store:": what its files are made of. From Panos 1.40, module 48 (14FA4 to 15101,
   1515C to 151F8, 1610F to 16192). The other files are: store_device_path.c    finds files
     store_device_change.c  makes, deletes and renames them
     store_device_open.c    files that are open
     store_device_stream.c  the streams of those
     store_device_driver.c  the driver: what File can ask for
     store_device_information.c  what is known about files, and lists of them */
#include "machine.h"
#include "store_device_private.h"

struct store_device store_device = {.sections = NIL};
int32_t store_device_extent_size = 16400;

enum {
    MAGIC_FREE = 0x35C43425,
    DIRECTORIES_IN_SECTION = 10,
};

/* Room for some directories. When they are all in use, another section is added to the chain. */
struct section {
    struct store_file directories[DIRECTORIES_IN_SECTION];
    address_t next; /* or NIL */
};

/* Acorn: 047C4, 047DA */
result_t StoreDevice_Error(uint32_t code)
{
    return Error_WithText(FACILITY_FILE, code, "", 1);
}

result_t StoreDevice_NameError(uint32_t code, const char *name, uint32_t count)
{
    return Error_WithText(FACILITY_FILE, code, name, count);
}

/* ---- Directories ---- */

/* Returns a section with every directory free, or NIL. */
static address_t new_section(void)
{
    address_t address;

    if (Store_SystemAllocate(&address, sizeof(struct section)) < 0) {
        return NIL;
    }
    struct section *section = AT(address);
    section->next = NIL;
    for (uint32_t i = 0; i < DIRECTORIES_IN_SECTION; i++) {
        section->directories[i].magic = MAGIC_FREE;
    }
    return address;
}

/* Finds a free record for a directory, or returns NIL. It stays free until its magic is set.
   Acorn: 14FBF */
static address_t find_free(void)
{
    address_t *link = &store_device.sections;

    for (;;) {
        if (*link == NIL) {
            *link = new_section();
            if (*link == NIL) {
                return NIL;
            }
        }
        struct section *section = AT(*link);
        for (uint32_t i = 0; i < DIRECTORIES_IN_SECTION; i++) {
            if (section->directories[i].magic != STORE_DIRECTORY_USED) {
                return ADDRESS_OF(&section->directories[i]);
            }
        }
        link = &section->next;
    }
}

address_t StoreDevice_NewDirectory(void)
{
    return find_free();
}

static bool is_empty(const struct section *section)
{
    for (uint32_t i = 0; i < DIRECTORIES_IN_SECTION; i++) {
        if (section->directories[i].magic == STORE_DIRECTORY_USED) {
            return false;
        }
    }
    return true;
}

/* Frees the record of a directory. If its section has no others, gives that back. The first section
   always has the root. Acorn: 1508A */
void StoreDevice_FreeDirectory(address_t directory)
{
    address_t *link = &store_device.sections;

    StoreDevice_File(directory)->magic = MAGIC_FREE;
    while (directory < *link || directory >= *link + sizeof(struct section)) {
        link = &((struct section *)AT(*link))->next;
    }
    address_t address = *link;
    const struct section *section = AT(address);
    if (is_empty(section)) {
        *link = section->next;
        Store_SystemDeallocate(address);
    }
}

/* ---- Extents ---- */

/* Makes an extent for this many bytes, or for as many as there is room for, up to a limit, if the
   size is negative. For no bytes it is NIL. Acorn: 1515C */
result_t StoreDevice_NewExtent(address_t *extent, int32_t size)
{
    const int32_t start = sizeof(struct extent);
    int32_t wanted = size < 0 ? -store_device_extent_size : size + start;

    if (wanted == start) {
        *extent = NIL;
        return 0;
    }
    result_t result = Store_SystemAllocate(extent, wanted);
    if (result < 0) {
        *extent = NIL;
        return result;
    }
    if (wanted < 0) {
        wanted = result;
    }
    if (wanted <= start) {
        Store_SystemDeallocate(*extent);
        return StoreDevice_Error(STORE_NO_ROOM);
    }
    struct extent *new = AT(*extent);
    new->data = *extent + sizeof(struct extent);
    new->high = (uint32_t)(wanted - start - 1);
    new->unused = 0;
    new->next = NIL;
    return 0;
}

/* Gives back an extent and those after it. Acorn: 151DA */
void StoreDevice_FreeExtents(address_t *extent)
{
    while (*extent != NIL) {
        address_t next = ((const struct extent *)AT(*extent))->next;

        Store_SystemDeallocate(*extent);
        *extent = next;
    }
}

/* Finds the extent that a byte of a file is in. Returns the offset of the byte in that. If the file
   doesn't have so many extents, adds more if "extend" is true, and otherwise sets *extent to NIL.
   The byte can be past the end of the file, as an extent can have more room than is used. Acorn:
   1610F */
result_t StoreDevice_FindOffset(address_t file, uint32_t offset, address_t *extent, bool extend)
{
    address_t *link = &StoreDevice_File(file)->data;

    for (;;) {
        if (*link == NIL) {
            if (!extend) {
                *extent = NIL;
                return 0;
            }
            result_t result = StoreDevice_NewExtent(link, -1);
            if (result < 0) {
                return result;
            }
        }
        struct extent *found = AT(*link);
        *extent = *link;
        if (offset <= found->high) {
            return (result_t)offset;
        }
        offset -= found->high + 1;
        link = &found->next;
    }
}

/* ---- Starting ---- */

/* Acorn: 074E1 in module 23 */
result_t StoreDevice_Start(void)
{
    static const char name[] = "store";

    return IO_AddDevice(name, sizeof name - 1, StoreDevice_Driver);
}
