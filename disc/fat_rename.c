/* FAT: giving files and directories new names, perhaps in other directories. */
#include "fat_private.h"

enum {
    PARENT_SLOT = 1, /* a directory has itself in slot 0, and its parent in slot 1 */
    DEEPEST = 128,
};

/* Is a directory the same as another, or inside it? Goes up from it to the root. Returns 1 or
   0. */
static result_t is_inside(struct fat *fat, uint32_t cluster, uint32_t outer)
{
    for (int i = 0; i < DEEPEST; i++) {
        struct fat_directory directory;
        uint8_t slot[SLOT_SIZE];

        if (cluster == outer) {
            return 1;
        }
        if (cluster == 0 || cluster == fat->root_cluster) {
            return 0;
        }
        fat_directory_start(&directory, cluster);
        result_t result = fat_slot_read(fat, &directory, PARENT_SLOT, slot);
        if (result <= 0) {
            return result < 0 ? result : -FILING_BROKEN_DIRECTORY;
        }
        cluster = fat_slot_cluster(slot);
    }
    return -FILING_BROKEN_DIRECTORY;
}

/* Finds the directory that the new name goes in, and checks that it can go there. */
static result_t check_target(struct fat *fat, const char *to, const struct fat_entry *old,
                             uint32_t old_parent, struct fat_directory *directory, char *name)
{
    struct fat_entry other;
    result_t result = fat_path_parent(fat, to, directory, name);

    if (result >= 0) {
        result = fat_entry_find(fat, directory, name, &other);
    }
    if (result < 0) {
        return result;
    }
    if (result > 0 && (directory->first != old_parent || other.last_slot != old->last_slot)) {
        return -FILING_ALREADY_EXISTS;
    }
    if (directory->first != old_parent && fat_slot_is_directory(old->slot)) {
        result = is_inside(fat, directory->first, fat_slot_cluster(old->slot));
        if (result != 0) {
            return result < 0 ? result : -FILING_BAD_RENAME;
        }
    }
    return 0;
}

/* A directory that has a new parent has to know it. */
static result_t tell_directory(struct fat *fat, uint32_t cluster, uint32_t parent)
{
    struct fat_directory directory;
    uint8_t slot[SLOT_SIZE];

    fat_directory_start(&directory, cluster);
    result_t result = fat_slot_read(fat, &directory, PARENT_SLOT, slot);
    if (result > 0) {
        fat_slot_set_cluster(slot, parent == fat->root_cluster ? 0 : parent);
        result = fat_slot_write(fat, &directory, PARENT_SLOT, slot);
    }
    return result < 0 ? result : 0;
}

result_t fat_rename(struct volume *volume, const char *from, const char *to)
{
    struct fat *fat = (struct fat *)volume;
    struct fat_directory old_directory;
    struct fat_directory directory;
    struct fat_entry old;
    char name[LONGEST_FILE_NAME + 1];
    uint8_t slot[SLOT_SIZE];

    result_t result = fat_path_find(fat, from, &old_directory, &old);
    if (result < 0) {
        return result;
    }
    if ((old.slot[SLOT_ATTRIBUTES] & FAT_READ_ONLY) != 0) {
        return -FILING_LOCKED;
    }
    result = check_target(fat, to, &old, old_directory.first, &directory, name);
    if (result < 0) {
        return result;
    }
    /* If the machine stops between these, the file has both names. That is better than none. */
    bytes_copy(slot, old.slot, SLOT_SIZE);
    result = fat_entry_insert(fat, &directory, name, slot);
    if (result >= 0) {
        result = fat_entry_remove(fat, &old_directory, &old);
    }
    if (result >= 0 && fat_slot_is_directory(slot) && directory.first != old_directory.first) {
        result = tell_directory(fat, fat_slot_cluster(slot), directory.first);
    }
    return result;
}
