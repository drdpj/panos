/* Loader: finding out what is in an image, and getting the memory that it needs. From Panos 1.40,
   module 19 (0405D to 044F5). */
#include "loader_private.h"
#include "machine.h"

enum {
    IMAGE_MAGIC = 0x22331480,
    SMALLEST_IMAGE = 156,
    MOST_MODULES = 4096,
    FEWEST_LINKS = 4,
    SECTION_UNIT = 16, /* the size of a section in the file is a multiple of this */
    MODULE_SIZE = 16,
};

static uint32_t round_up(uint32_t number, uint32_t unit)
{
    return (number + unit - 1) / unit * unit;
}

static const struct image_header *header_of(const struct image *image)
{
    return AT(image->address);
}

/* ---- The file ---- */

static bool is_good_header(const struct image *image)
{
    if (image->length % 4 != 0 || image->length < SMALLEST_IMAGE) {
        return false;
    }
    const struct image_header *header = header_of(image);
    return header->magic == IMAGE_MAGIC && header->module_count != 0 &&
           header->module_count <= MOST_MODULES && header->link_count >= FEWEST_LINKS &&
           header->read_only_size % 4 == 0 && header->names_size % 4 == 0 &&
           header->kind <= IMAGE_SYSTEM;
}

/* Works out where everything is in the file, and how big the sections are. Returns the length that
   the file should have. Acorn: 04178 */
static uint32_t measure(struct image *image)
{
    const struct image_header *header = header_of(image);
    struct program_section *sections = image->sections;
    uint32_t place_count = 0;

    for (uint32_t i = 0; i < sizeof header->place_counts / sizeof *header->place_counts; i++) {
        place_count += header->place_counts[i];
    }
    image->links_how =
        (uint32_t)sizeof *header + (round_up(header->module_count, 2) * 2); /* 2 bytes for each */
    image->places = image->links_how + (round_up(header->link_count, 8) / 2);
    image->names = image->places + (4 * place_count);
    image->modules = image->names + header->names_size;
    image->sections_at = image->modules + (header->module_count * MODULE_SIZE);
    sections[SECTION_PURE].size = round_up(header->pure_size, SECTION_UNIT);
    sections[SECTION_READ_ONLY].size =
        round_up(header->read_only_size + (4 * header->link_count), SECTION_UNIT);
    sections[SECTION_WRITEABLE].size = round_up(header->writeable_size, SECTION_UNIT);
    sections[SECTION_UNINITIALISED].size = round_up(header->uninitialised_size, 4);
    return image->sections_at + sections[SECTION_PURE].size + sections[SECTION_READ_ONLY].size +
           sections[SECTION_WRITEABLE].size;
}

/* ---- Memory ---- */

/* Allocates the real entries of the modules, and puts them in the list of the program. The image's
   own table is told where each one is. Acorn: 0405D */
static result_t allocate_modules(const struct image *image)
{
    address_t *last = &loader_current()->modules;
    uint32_t *copy = AT(image->address + image->modules);

    for (uint32_t i = 0; i < header_of(image)->module_count; i++) {
        address_t address;
        result_t result = Store_SystemAllocateModule(&address);

        if (result < 0) {
            return result;
        }
        struct module_entry *entry = AT(address);
        copy[(4 * i) + 3] = address;
        entry->next = NIL;
        *last = address;
        last = &entry->next;
    }
    return 0;
}

static result_t allocate_uninitialised(struct image *image)
{
    struct program_section *section = &image->sections[SECTION_UNINITIALISED];

    image->has_own_block = true;
    return Store_SystemAllocateHere(&section->address, (int32_t)section->size);
}

/* Finds places for the sections of an image that is in "store:". The code stays in the file. The
   constants and variables are copied, as they are changed. Acorn: 0427C */
static result_t place_from_store(struct image *image)
{
    struct program_section *sections = image->sections;
    const uint32_t size = sections[SECTION_READ_ONLY].size + sections[SECTION_WRITEABLE].size;
    const address_t pure = image->address + image->sections_at;

    sections[SECTION_PURE].address = pure;
    result_t result = Store_SystemAllocateHere(&sections[SECTION_READ_ONLY].address, (int32_t)size);
    if (result < 0) {
        return result;
    }
    sections[SECTION_WRITEABLE].address =
        sections[SECTION_READ_ONLY].address + sections[SECTION_READ_ONLY].size;
    if (sections[SECTION_UNINITIALISED].size != 0) {
        result = allocate_uninitialised(image);
        if (result < 0) {
            return result;
        }
    } else {
        sections[SECTION_UNINITIALISED].address = 0;
    }
    loader_copy_words(pure + sections[SECTION_PURE].size, sections[SECTION_READ_ONLY].address,
                      size);
    return 0;
}

/* Finds places for the sections of any other image. They will be moved to the start of the memory
   that the file is in. If there is room after them for the uninitialised section, it goes there.
   Sets *end to the end of what is used. Acorn: 0430B */
static result_t place_in_file(struct image *image, address_t *end)
{
    struct program_section *sections = image->sections;
    address_t next = image->address;

    for (uint32_t i = SECTION_PURE; i <= SECTION_WRITEABLE; i++) {
        sections[i].address = next;
        next += sections[i].size;
    }
    *end = next;
    const uint32_t size = sections[SECTION_UNINITIALISED].size;
    if (next - image->address + size > image->length) {
        return allocate_uninitialised(image);
    }
    sections[SECTION_UNINITIALISED].address = next;
    *end = next + size;
    return 0;
}

/* Moves the sections to where they will be, over the start of the file. */
static void move_sections(const struct image *image)
{
    const struct program_section *last = &image->sections[SECTION_WRITEABLE];

    loader_copy_words(image->address + image->sections_at, image->address,
                      last->address + last->size - image->address);
}

/* Acorn: 040CF */
static void clear(const struct program_section *section)
{
    uint32_t *words = AT(section->address);

    for (uint32_t i = 0; i < section->size / 4; i++) {
        words[i] = 0;
    }
}

/* ---- All of it ---- */

/* Says where the program is, for whatever wants to know. */
static void keep_places(const struct image *image)
{
    struct loaded_program *program = loader_current();

    program->module_count = header_of(image)->module_count;
    program->has_own_block = image->has_own_block;
    program->in_store = image->in_store;
    for (uint32_t i = 0; i < SECTION_COUNT; i++) {
        program->sections[i] = image->sections[i];
    }
}

/* Makes a program from an image that has been loaded, so that it can be run. If that can't be done,
   what has been allocated goes when the environment does. Acorn: 040FD */
result_t loader_prepare(struct image *image, address_t *entry, uint32_t *kind)
{
    address_t end = image->address + image->length;

    if (!is_good_header(image) || measure(image) != image->length) {
        return LOADER_ERROR(LOADER_BAD_IMAGE);
    }
    image->has_own_block = false;
    result_t result = allocate_modules(image);
    if (result < 0) {
        return result;
    }
    result = image->in_store ? place_from_store(image) : place_in_file(image, &end);
    if (result < 0) {
        return result;
    }
    result = loader_relocate(image, entry);
    if (result < 0) {
        return result;
    }
    *kind = header_of(image)->kind;
    keep_places(image);
    if (!image->in_store) {
        move_sections(image);
    }
    clear(&image->sections[SECTION_UNINITIALISED]);
    if (end != image->address + image->length) {
        Store_SystemDeallocateTop(image->address, end);
    }
    return 0;
}
