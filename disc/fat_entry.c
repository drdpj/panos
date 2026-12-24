/* FAT: finding files in a directory, putting them there, and removing them. */
#include "fat_private.h"

enum {
    LONG_CHECK = 13,
    LAST_PART = 0x40,
    PART_NUMBER = 0x1F,
    END_OF_DIRECTORY = 0,
    DELETED = 0xE5,
    MOST_SHORT_NAMES = 99999, /* that differ only in the number at their end */
};

/* A long name, as it is read from the slots before a file. */
struct long_name {
    uint32_t next_part; /* the part that should come next, or 0 if there is no name */
    uint32_t first_slot;
    uint8_t check;
    bool good;
};

/* ---- Finding ---- */

/* Takes in the next part of a long name. */
static void add_part(struct long_name *name, const uint8_t *slot, uint32_t index, char *text)
{
    uint32_t part = slot[0] & PART_NUMBER;

    if ((slot[0] & LAST_PART) != 0) {
        name->first_slot = index;
        name->next_part = part;
        name->check = slot[LONG_CHECK];
        name->good = true;
    }
    if (part == 0 || part != name->next_part || slot[LONG_CHECK] != name->check ||
        !fat_long_get(slot, text)) {
        name->good = false;
        name->next_part = 0;
        return;
    }
    name->next_part--;
}

/* Finds the next file at or after a slot. Returns 1, or 0 if there are no more. */
result_t fat_entry_next(struct fat *fat, struct fat_directory *directory, uint32_t from,
                        struct fat_entry *entry)
{
    struct long_name name = {.good = false};

    for (uint32_t index = from;; index++) {
        const uint8_t *slot = entry->slot;
        result_t result = fat_slot_read(fat, directory, index, entry->slot);

        if (result <= 0 || slot[0] == END_OF_DIRECTORY) {
            return result < 0 ? result : 0;
        }
        bool deleted = slot[0] == DELETED;
        uint32_t attributes = slot[SLOT_ATTRIBUTES];
        if (!deleted && (attributes & FAT_LONG_NAME) == FAT_LONG_NAME) {
            add_part(&name, slot, index, entry->name);
        } else if (deleted || (attributes & FAT_LABEL) != 0) {
            name.good = false;
        } else {
            entry->last_slot = index;
            entry->first_slot = name.first_slot;
            if (!name.good || name.next_part != 0 || name.check != fat_short_check(slot)) {
                entry->first_slot = index;
                fat_short_to_name(slot, entry->name);
            }
            return 1;
        }
    }
}

/* Looks for a file by either of its names. Returns 1, or 0 if it isn't there. */
result_t fat_entry_find(struct fat *fat, struct fat_directory *directory, const char *name,
                        struct fat_entry *entry)
{
    result_t result = fat_entry_next(fat, directory, 0, entry);

    while (result > 0) {
        char short_name[SHORT_NAME_SIZE + 2];

        fat_short_to_name(entry->slot, short_name);
        if (fat_names_same(entry->name, name) || fat_names_same(short_name, name)) {
            return 1;
        }
        result = fat_entry_next(fat, directory, entry->last_slot + 1, entry);
    }
    return result;
}

/* ---- Putting files in ---- */

/* Is a short name in use? Returns 1 or 0. */
static result_t is_short_used(struct fat *fat, struct fat_directory *directory,
                              const uint8_t *short_name)
{
    struct fat_entry entry;
    result_t result = fat_entry_next(fat, directory, 0, &entry);

    while (result > 0) {
        bool same = true;

        for (int i = 0; i < SHORT_NAME_SIZE; i++) {
            same = same && entry.slot[i] == short_name[i];
        }
        if (same) {
            return 1;
        }
        result = fat_entry_next(fat, directory, entry.last_slot + 1, &entry);
    }
    return result;
}

/* Finds a short name for a long one, that no other file here has. */
static result_t choose_short(struct fat *fat, struct fat_directory *directory, const char *name,
                             uint8_t *short_name)
{
    for (uint32_t number = 1; number <= MOST_SHORT_NAMES; number++) {
        fat_make_short(name, number, short_name);
        result_t result = is_short_used(fat, directory, short_name);
        if (result <= 0) {
            return result;
        }
    }
    return -FILING_DIRECTORY_FULL;
}

/* Finds slots together that are free, and makes the directory longer if it has to. Sets *at_end if
   they are after the last file. */
static result_t find_room(struct fat *fat, struct fat_directory *directory, uint32_t count,
                          uint32_t *first, bool *at_end)
{
    uint8_t slot[SLOT_SIZE];
    uint32_t found = 0;

    *at_end = false;
    for (uint32_t index = 0; found < count; index++) {
        result_t result = fat_slot_read(fat, directory, index, slot);

        if (result == 0) {
            result = fat_directory_extend(fat, directory);
            if (result >= 0) {
                *at_end = true;
                result = fat_slot_read(fat, directory, index, slot);
            }
            if (result == 0) {
                return -FILING_DIRECTORY_FULL; /* it has as many as there can be */
            }
        }
        if (result < 0) {
            return result;
        }
        if (slot[0] == END_OF_DIRECTORY) {
            *at_end = true;
        }
        if (*at_end || slot[0] == DELETED) {
            if (found == 0) {
                *first = index;
            }
            found++;
        } else {
            found = 0;
        }
    }
    return 0;
}

/* Writes the slots of a file. Its own is last, so until then there is no file here. */
static result_t write_slots(struct fat *fat, struct fat_directory *directory, const char *name,
                            uint32_t parts, uint32_t first, const uint8_t *slot)
{
    uint8_t part_slot[SLOT_SIZE];
    uint32_t length = 0;

    while (name[length]) {
        length++;
    }
    for (uint32_t part = parts; part > 0; part--) {
        fat_long_put(part_slot, name, length, part, fat_short_check(slot));
        result_t result = fat_slot_write(fat, directory, first + parts - part, part_slot);
        if (result < 0) {
            return result;
        }
    }
    return fat_slot_write(fat, directory, first + parts, slot);
}

/* Puts a file in a directory. "slot" has everything about it but its short name. */
result_t fat_entry_insert(struct fat *fat, struct fat_directory *directory, const char *name,
                          uint8_t *slot)
{
    static const uint8_t end[SLOT_SIZE];
    uint32_t parts = 0;
    uint32_t first = 0;
    bool at_end;
    result_t result = 0;

    slot[SLOT_SMALL_LETTERS] = 0;
    if (!fat_name_to_short(name, slot)) {
        uint32_t length = 0;

        while (name[length]) {
            length++;
        }
        parts = fat_long_parts(length);
        result = choose_short(fat, directory, name, slot);
    }
    if (result >= 0) {
        result = find_room(fat, directory, parts + 1, &first, &at_end);
    }
    if (result >= 0 && at_end) {
        /* What is after the end can be anything, so the end has to be moved first. */
        result = fat_slot_write(fat, directory, first + parts + 1, end);
    }
    if (result >= 0) {
        result = write_slots(fat, directory, name, parts, first, slot);
    }
    return result < 0 ? result : 0;
}

/* ---- Removing them ---- */

/* The file's own slot is first, so that it never has only a part of its name. */
result_t fat_entry_remove(struct fat *fat, struct fat_directory *directory,
                          const struct fat_entry *entry)
{
    uint8_t slot[SLOT_SIZE];

    for (uint32_t i = entry->last_slot + 1; i > entry->first_slot; i--) {
        result_t result = fat_slot_read(fat, directory, i - 1, slot);

        if (result > 0) {
            slot[0] = DELETED;
            result = fat_slot_write(fat, directory, i - 1, slot);
        }
        if (result <= 0) {
            return result < 0 ? result : -FILING_BROKEN_DIRECTORY;
        }
    }
    return 0;
}
