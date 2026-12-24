/* ADFS: saving, deleting and changing files.

   A change writes to several places. If the machine stops halfway, the disc must still make sense.
   So the order is: first what nothing points to yet, then the map with it allocated, then the
   directory that points to it, and only then the map with what isn't wanted any more released. At
   worst some sectors are lost.

   If a change fails, the map is read again, as it may be wrong in memory. */
#include "adfs_private.h"

/* Forgets the changes to the map. Returns the error. */
static result_t give_up(struct adfs *adfs, result_t error)
{
    (void)adfs_map_read(adfs);
    return error;
}

/* Releases the sectors of a file that no directory has any more. */
static result_t release(struct adfs *adfs, const struct adfs_entry *entry)
{
    result_t result = adfs_map_release(adfs, entry->sector, adfs_sectors(entry->length));

    if (result < 0) {
        return give_up(adfs, result);
    }
    return adfs_map_write(adfs) ? 0 : -FILING_DISC_ERROR;
}

/* ---- Saving ---- */

/* Writes the data of a file. What is left of the last sector is filled with zeros. */
static bool write_data(struct adfs *adfs, uint32_t sector, const uint8_t *data, uint32_t length)
{
    uint32_t whole = length / SECTOR_SIZE;
    uint8_t last[SECTOR_SIZE];

    if (whole != 0 && !adfs->device->write(adfs->device, sector, whole, data)) {
        return false;
    }
    if (length % SECTOR_SIZE == 0) {
        return true;
    }
    bytes_clear(last, SECTOR_SIZE);
    bytes_copy(last, data + (whole * SECTOR_SIZE), length % SECTOR_SIZE);
    return adfs->device->write(adfs->device, sector + whole, 1, last);
}

/* Finds room for a file, apart from the one that it replaces. Only if the disc is too full for that
   may it use the old file's sectors. Then *released is true. */
static result_t find_room(struct adfs *adfs, const struct adfs_entry *old, struct adfs_entry *new,
                          bool *released)
{
    uint32_t sectors = adfs_sectors(new->length);

    *released = false;
    if (sectors == 0) {
        new->sector = adfs_map_first_free(adfs);
        return 0;
    }
    if (adfs_map_allocate(adfs, sectors, &new->sector)) {
        return 0;
    }
    if (old) {
        result_t result = adfs_map_release(adfs, old->sector, adfs_sectors(old->length));

        if (result < 0) {
            return result;
        }
        *released = true;
        if (adfs_map_allocate(adfs, sectors, &new->sector)) {
            return 0;
        }
    }
    return -FILING_DISC_FULL;
}

/* Can a new file take the place of this one? */
static result_t check_replaced(const struct adfs_entry *old)
{
    if (old->is_directory) {
        return -FILING_ALREADY_EXISTS;
    }
    return (old->attributes & FILE_LOCKED) != 0 ? -FILING_LOCKED : 0;
}

/* Puts a new file, whose data has been written, in the directory. */
static result_t put_in_directory(struct adfs *adfs, struct adfs_entry *new)
{
    uint32_t index;

    if (adfs_directory_find(adfs, new->name, &index)) {
        adfs_directory_remove(adfs, index);
    }
    adfs_directory_changed(adfs);
    new->sequence = adfs_directory_sequence(adfs);
    result_t result = adfs_directory_insert(adfs, new);
    if (result < 0) {
        return result;
    }
    if (!adfs_map_write(adfs) || !adfs_directory_write(adfs)) {
        return -FILING_DISC_ERROR;
    }
    return 0;
}

result_t adfs_save(struct volume *volume, const char *path, const struct file *file,
                   const void *data)
{
    struct adfs *adfs = (struct adfs *)volume;
    struct adfs_entry new = {
        .load = file->load,
        .execute = file->execute,
        .length = file->length,
        .attributes = file->attributes,
    };
    struct adfs_entry old;
    uint32_t index;
    bool released;

    result_t result = adfs_path_parent(adfs, path, new.name);
    if (result < 0) {
        return result;
    }
    bool replaces = adfs_directory_find(adfs, new.name, &index);
    if (replaces) {
        adfs_directory_get(adfs, index, &old);
        result = check_replaced(&old);
        if (result < 0) {
            return result;
        }
    }
    result = find_room(adfs, replaces ? &old : 0, &new, &released);
    if (result >= 0 && !write_data(adfs, new.sector, data, new.length)) {
        result = -FILING_DISC_ERROR;
    }
    if (result >= 0) {
        result = put_in_directory(adfs, &new);
    }
    if (result < 0) {
        return give_up(adfs, result);
    }
    return replaces && !released ? release(adfs, &old) : 0;
}

/* ---- Other changes ---- */

result_t adfs_set(struct volume *volume, const char *path, const struct file *file)
{
    struct adfs *adfs = (struct adfs *)volume;
    struct adfs_entry entry;
    uint32_t index;
    result_t result = adfs_path_find(adfs, path, &entry);

    if (result < 0) {
        return result;
    }
    if (entry.sector == ADFS_ROOT) {
        return -FILING_BAD_NAME;
    }
    entry.load = file->load;
    entry.execute = file->execute;
    entry.attributes = file->attributes;
    if (adfs_directory_find(adfs, entry.name, &index)) {
        adfs_directory_remove(adfs, index);
    }
    (void)adfs_directory_insert(adfs, &entry); /* there is room, as one has just gone */
    return adfs_directory_write(adfs) ? 0 : -FILING_DISC_ERROR;
}

/* Can this be deleted? It uses the directory in memory. */
static result_t check_removed(struct adfs *adfs, const struct adfs_entry *entry)
{
    if (entry->sector == ADFS_ROOT) {
        return -FILING_BAD_NAME;
    }
    if ((entry->attributes & FILE_LOCKED) != 0) {
        return -FILING_LOCKED;
    }
    if (!entry->is_directory) {
        return 0;
    }
    result_t result = adfs_directory_read(adfs, entry->sector);
    if (result < 0) {
        return result;
    }
    return adfs_directory_count(adfs) != 0 ? -FILING_DIRECTORY_NOT_EMPTY : 0;
}

result_t adfs_remove(struct volume *volume, const char *path)
{
    struct adfs *adfs = (struct adfs *)volume;
    struct adfs_entry entry;
    uint32_t index;
    result_t result = adfs_path_find(adfs, path, &entry);

    if (result >= 0) {
        result = check_removed(adfs, &entry);
    }
    if (result >= 0) {
        result = adfs_path_parent(adfs, path, entry.name);
    }
    if (result < 0) {
        return result;
    }
    if (adfs_directory_find(adfs, entry.name, &index)) {
        adfs_directory_remove(adfs, index);
    }
    adfs_directory_changed(adfs);
    if (!adfs_directory_write(adfs)) {
        return -FILING_DISC_ERROR;
    }
    return release(adfs, &entry);
}

/* Writes a new empty directory, and leaves its parent in memory. */
static result_t write_new_directory(struct adfs *adfs, const struct adfs_entry *new)
{
    uint32_t parent = adfs->directory_sector;

    adfs_directory_clear(adfs, new->sector, new->name, parent);
    if (!adfs_directory_write(adfs)) {
        return -FILING_DISC_ERROR;
    }
    return adfs_directory_read(adfs, parent);
}

result_t adfs_make_directory(struct volume *volume, const char *path)
{
    struct adfs *adfs = (struct adfs *)volume;
    struct adfs_entry new = {
        .length = ADFS_DIRECTORY_SIZE,
        .attributes = FILE_READ | FILE_WRITE,
        .is_directory = true,
    };
    uint32_t index;

    result_t result = adfs_path_parent(adfs, path, new.name);
    if (result < 0) {
        return result;
    }
    if (adfs_directory_find(adfs, new.name, &index)) {
        return -FILING_ALREADY_EXISTS;
    }
    if (!adfs_map_allocate(adfs, ADFS_DIRECTORY_SECTORS, &new.sector)) {
        return -FILING_DISC_FULL;
    }
    result = write_new_directory(adfs, &new);
    if (result >= 0) {
        result = put_in_directory(adfs, &new);
    }
    return result < 0 ? give_up(adfs, result) : 0;
}
