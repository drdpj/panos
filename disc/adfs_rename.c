/* ADFS: giving files and directories new names, perhaps in other directories. */
#include "adfs_private.h"

enum {
    PARENT = 0x4D6, /* where a directory has the sector of its parent */
    DEEPEST = 64,
};

/* Is a directory the same as another, or inside it? Goes up from it to the root. */
static result_t is_inside(struct adfs *adfs, uint32_t sector, uint32_t outer)
{
    for (int i = 0; i < DEEPEST; i++) {
        if (sector == outer) {
            return 1;
        }
        if (sector == ADFS_ROOT) {
            return 0;
        }
        result_t result = adfs_directory_read(adfs, sector);
        if (result < 0) {
            return result;
        }
        sector = bytes_get(&adfs->directory[PARENT], 3);
    }
    return -FILING_BROKEN_DIRECTORY;
}

/* Checks the new path. Sets the new name, and the sector of the directory that it is in. */
static result_t check_target(struct adfs *adfs, const char *to, const struct adfs_entry *old,
                             uint32_t old_parent, char *name, uint32_t *parent)
{
    uint32_t index;
    struct adfs_entry other;

    result_t result = adfs_path_parent(adfs, to, name);
    if (result < 0) {
        return result;
    }
    *parent = adfs->directory_sector;
    if (adfs_directory_find(adfs, name, &index)) {
        adfs_directory_get(adfs, index, &other);
        if (*parent != old_parent || other.sector != old->sector ||
            !adfs_directory_find(adfs, old->name, &index)) {
            return -FILING_ALREADY_EXISTS;
        }
    }
    if (*parent != old_parent && old->is_directory) {
        result = is_inside(adfs, *parent, old->sector);
        if (result != 0) {
            return result < 0 ? result : -FILING_BAD_RENAME;
        }
    }
    return 0;
}

/* Takes a name out of the directory in memory. */
static void take_out(struct adfs *adfs, const char *name)
{
    uint32_t index;

    if (adfs_directory_find(adfs, name, &index)) {
        adfs_directory_remove(adfs, index);
    }
}

/* Reads a directory, changes one name in it for another, and writes it. Either may be null. */
static result_t change_directory(struct adfs *adfs, uint32_t sector, const char *old_name,
                                 struct adfs_entry *new)
{
    result_t result = adfs_directory_read(adfs, sector);

    if (result < 0) {
        return result;
    }
    if (old_name) {
        take_out(adfs, old_name);
    }
    adfs_directory_changed(adfs);
    if (new) {
        result = adfs_directory_insert(adfs, new);
        if (result < 0) {
            return result;
        }
    }
    return adfs_directory_write(adfs) ? 0 : -FILING_DISC_ERROR;
}

/* A directory that has a new name or parent has to know it. */
static result_t tell_directory(struct adfs *adfs, const struct adfs_entry *entry, uint32_t parent)
{
    result_t result = adfs_directory_read(adfs, entry->sector);

    if (result < 0) {
        return result;
    }
    adfs_directory_set_name(adfs, entry->name, parent);
    adfs_directory_changed(adfs);
    return adfs_directory_write(adfs) ? 0 : -FILING_DISC_ERROR;
}

result_t adfs_rename(struct volume *volume, const char *from, const char *to)
{
    struct adfs *adfs = (struct adfs *)volume;
    struct adfs_entry old;
    uint32_t parent;

    result_t result = adfs_path_find(adfs, from, &old);
    if (result < 0) {
        return result;
    }
    if (old.sector == ADFS_ROOT) {
        return -FILING_BAD_NAME;
    }
    if ((old.attributes & FILE_LOCKED) != 0) {
        return -FILING_LOCKED;
    }

    uint32_t old_parent = adfs->directory_sector;
    struct adfs_entry new = old;
    result = check_target(adfs, to, &old, old_parent, new.name, &parent);
    if (result < 0) {
        return result;
    }
    if (parent == old_parent) {
        result = change_directory(adfs, parent, old.name, &new);
    } else {
        /* If the machine stops between these, the file is in both. That is better than in none. */
        result = change_directory(adfs, parent, 0, &new);
        if (result >= 0) {
            result = change_directory(adfs, old_parent, old.name, 0);
        }
    }
    if (result >= 0 && old.is_directory) {
        result = tell_directory(adfs, &new, parent);
    }
    return result;
}
