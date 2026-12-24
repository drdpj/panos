/* Loader: relocating an image, which puts the real addresses in it. From Panos 1.40, module 19
   (03C03 to 0405D). */
#include "loader_private.h"
#include "machine.h"

enum {
    MODULE_WORDS = 4, /* in an entry of the image's own module table. The last is for the Loader, */
    REAL_ENTRY = 3,   /* which keeps the address of the module's real entry in it */
    NAME_UNIT = 4,    /* places of names are counted in these */
};

/* ---- Words of the image ---- */

/* A word can be at any address, even an odd one. */
static uint32_t get_word(address_t address)
{
    const uint8_t *bytes = AT(address);

    return bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static void put_word(address_t address, uint32_t word)
{
    uint8_t *bytes = AT(address);

    for (int i = 0; i < 4; i++) {
        bytes[i] = (uint8_t)(word >> (8 * i));
    }
}

/* Copies words, the first one first. The places may overlap if "to" is the lower.
   Acorn: 0BDC2 */
void loader_copy_words(address_t from, address_t to, uint32_t size)
{
    for (uint32_t i = 0; i < size / 4; i++) {
        put_word(to + (4 * i), get_word(from + (4 * i)));
    }
}

static const struct image_header *header_of(const struct image *image)
{
    return AT(image->address);
}

/* Gets one of a list of numbers of 4 bits. Acorn: 03C03, 03C19 */
static uint32_t get_nibble(const struct image *image, uint32_t offset, uint32_t index)
{
    const uint8_t *bytes = AT(image->address + offset);

    return (uint32_t)bytes[index / 2] >> (4 * (index % 2)) & 0xF;
}

/* ---- One word ---- */

/* The number of a module becomes the address of its real entry. Acorn: 03D32 */
static result_t relocate_module(const struct image *image, uint32_t *word)
{
    const uint32_t number = *word & 0xFFFF; /* from 1 */

    if (number == 0 || number > header_of(image)->module_count) {
        return LOADER_ERROR(LOADER_BAD_IMAGE);
    }
    const uint32_t index = ((number - 1) * MODULE_WORDS) + REAL_ENTRY;
    *word = (*word & 0xFFFF0000) | get_word(image->address + image->modules + (4 * index));
    return 0;
}

/* Finds the names that a word is about. Its lower half says where one is, and its upper half where
   its module's is.

   FAULT: this only checks where a name begins, and it can go on after the end of the names. If an
   image has no names at all, nothing is checked. Acorn: 03C54 */
static result_t find_names(const struct image *image, uint32_t word,
                           const struct loader_name **module, const struct loader_name **name)
{
    const uint32_t last = header_of(image)->names_size - NAME_UNIT;
    const uint32_t name_at = (word & 0xFFFF) * NAME_UNIT;
    const uint32_t module_at = (word >> 16) * NAME_UNIT;

    if (name_at > last || module_at > last) {
        return LOADER_ERROR(LOADER_BAD_IMAGE);
    }
    *name = AT(image->address + image->names + name_at);
    *module = AT(image->address + image->names + module_at);
    return 0;
}

/* Puts what two names stand for in place of a word that says where they are. Acorn: 03C9A, 03CD3 */
static result_t relocate_names(const struct image *image, uint32_t *word, uint32_t how)
{
    const struct loader_name *module;
    const struct loader_name *name;
    uint32_t value = 0;
    result_t result = find_names(image, *word, &module, &name);

    if (result < 0) {
        return result;
    }
    if (how == RELOCATE_PROCEDURE) {
        result = loader_find_procedure(&value, module, name);
    } else {
        result = loader_find_data(&value, module, name);
    }
    if (result < 0) {
        return result;
    }
    *word = value;
    return 0;
}

/* Acorn: 03D0C */
static result_t relocate(const struct image *image, uint32_t *word, uint32_t how)
{
    if (how == RELOCATE_NOTHING) {
        return 0;
    }
    if (how == RELOCATE_MODULE) {
        return relocate_module(image, word);
    }
    if (how <= RELOCATE_UNINITIALISED) {
        *word += image->sections[how - RELOCATE_PURE].address;
        return 0;
    }
    if (how <= RELOCATE_DATA) {
        return relocate_names(image, word, how);
    }
    return LOADER_ERROR(LOADER_BAD_IMAGE);
}

/* ---- Tables ---- */

/* Makes the real entry of each module from the one in the image. The fourth word isn't the
   image's to use, so it must not be relocated. Acorn: 03DA3 */
static result_t relocate_modules(const struct image *image)
{
    for (uint32_t i = 0; i < header_of(image)->module_count * MODULE_WORDS; i++) {
        const uint32_t part = i % MODULE_WORDS;
        const address_t from = image->address + image->modules + (4 * i);
        const uint32_t how = get_nibble(image, sizeof(struct image_header), i);

        if (part == REAL_ENTRY) {
            if (how != RELOCATE_NOTHING) {
                return LOADER_ERROR(LOADER_BAD_IMAGE);
            }
            continue;
        }
        if (how > RELOCATE_DATA) {
            return LOADER_ERROR(LOADER_BAD_IMAGE);
        }
        uint32_t *to = (uint32_t *)AT(get_word(from + (4 * (REAL_ENTRY - part)))) + part;
        *to = get_word(from);
        result_t result = relocate(image, to, how);
        if (result < 0) {
            return result;
        }
    }
    return 0;
}

/* Relocates the word at a place in memory. */
static result_t relocate_at(const struct image *image, address_t address, uint32_t how)
{
    uint32_t word = get_word(address);
    result_t result = relocate(image, &word, how);

    if (result >= 0) {
        put_word(address, word);
    }
    return result;
}

/* The link tables have the addresses of everything outside a module that it uses. "links" is where
   they are now. Acorn: 03E38 */
static result_t relocate_links(const struct image *image, address_t links)
{
    for (uint32_t i = 0; i < header_of(image)->link_count; i++) {
        result_t result =
            relocate_at(image, links + (4 * i), get_nibble(image, image->links_how, i));

        if (result < 0) {
            return result;
        }
    }
    return 0;
}

/* Relocates the other words. "first" is where the read-only section is in the file, and "now" is
   where it is in memory. The code can't have such words, as it may be shared. Acorn: 03F26 */
static result_t relocate_places(const struct image *image, uint32_t first, address_t now)
{
    const struct image_header *header = header_of(image);
    const uint32_t *places = AT(image->address + image->places);

    for (uint32_t how = RELOCATE_MODULE; how <= RELOCATE_DATA; how++) {
        for (uint32_t i = 0; i < header->place_counts[how - 1]; i++) {
            const uint32_t place = *places;

            places++;
            if (place < first || place > image->length - 4) {
                return LOADER_ERROR(LOADER_BAD_IMAGE);
            }
            result_t result = relocate_at(image, now + (place - first), how);
            if (result < 0) {
                return result;
            }
        }
    }
    return 0;
}

/* Relocates everything, and finds the procedure that is the program. The real entries of its
   modules must have been allocated. If the image is in "store:", its sections must have been copied
   from there.

   FAULT: what comes of the last part, the separate places, isn't looked at. So if one of them has a
   name that isn't found, or is wrong in some other way, the rest aren't relocated and the program
   is run like that. It should end with the error. Acorn: 043A5 */
result_t loader_relocate(const struct image *image, address_t *entry)
{
    const struct image_header *header = header_of(image);
    const uint32_t first = image->sections_at + image->sections[SECTION_PURE].size;
    const address_t now =
        image->in_store ? image->sections[SECTION_READ_ONLY].address : image->address + first;
    result_t result = relocate_modules(image);

    if (result < 0) {
        return result;
    }
    result = relocate_links(image, now + header->read_only_size);
    if (result < 0) {
        return result;
    }
    (void)relocate_places(image, first, now);
    *entry = header->entry;
    return relocate(image, entry, RELOCATE_MODULE);
}
