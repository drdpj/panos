/* ADFS: writing a part of a file, which can make it longer.

   A file has to be all in one place. If the sectors after it aren't free, it moves to the longest
   free piece of the disc, so that it can go on growing there. The order of the writes is as in
   adfs_change.c. */
#include "adfs_private.h"

enum {
    COPIED_AT_ONCE = 8, /* sectors */
};

/* Forgets the changes to the map. Returns the error. */
static result_t give_up(struct adfs *adfs, result_t error)
{
    (void)adfs_map_read(adfs);
    return error;
}

static bool copy_sectors(struct adfs *adfs, uint32_t from, uint32_t to, uint32_t count)
{
    uint8_t sectors[COPIED_AT_ONCE * SECTOR_SIZE];

    while (count != 0) {
        uint32_t some = count < COPIED_AT_ONCE ? count : COPIED_AT_ONCE;

        if (!adfs->device->read(adfs->device, from, some, sectors) ||
            !adfs->device->write(adfs->device, to, some, sectors)) {
            return false;
        }
        from += some;
        to += some;
        count -= some;
    }
    return true;
}

/* Gets more sectors for a file. If it has to move, copies what it has, and changes its sector. */
static result_t find_room(struct adfs *adfs, struct adfs_entry *entry, uint32_t old_sectors,
                          uint32_t new_sectors)
{
    uint32_t old_sector = entry->sector;

    if (old_sectors != 0 &&
        adfs_map_extend(adfs, old_sector + old_sectors, new_sectors - old_sectors)) {
        return 0;
    }
    if (!adfs_map_allocate_longest(adfs, new_sectors, &entry->sector)) {
        return -FILING_DISC_FULL;
    }
    return copy_sectors(adfs, old_sector, entry->sector, old_sectors) ? 0 : -FILING_DISC_ERROR;
}

/* Puts the new length and place of a file in its directory, which is in memory. */
static result_t change_entry(struct adfs *adfs, const struct adfs_entry *entry)
{
    uint32_t index;

    if (adfs_directory_find(adfs, entry->name, &index)) {
        adfs_directory_remove(adfs, index);
    }
    (void)adfs_directory_insert(adfs, entry); /* there is room, as one has just gone */
    return adfs_directory_write(adfs) ? 0 : -FILING_DISC_ERROR;
}

/* Writes past the end of a file. */
static result_t write_longer(struct adfs *adfs, const struct adfs_entry *old, uint32_t from,
                             uint32_t length, const uint8_t *data)
{
    struct adfs_entry new = *old;
    uint32_t old_sectors = adfs_sectors(old->length);
    result_t result = 0;

    new.length = from + length;
    if (adfs_sectors(new.length) != old_sectors) {
        result = find_room(adfs, &new, old_sectors, adfs_sectors(new.length));
    }
    if (result >= 0 && !bytes_write(adfs->device, new.sector, from, length, data)) {
        result = -FILING_DISC_ERROR;
    }
    if (result >= 0 && !adfs_map_write(adfs)) {
        result = -FILING_DISC_ERROR;
    }
    if (result >= 0) {
        result = change_entry(adfs, &new);
    }
    if (result < 0) {
        return give_up(adfs, result);
    }
    if (new.sector == old->sector || old_sectors == 0) {
        return 0;
    }
    result = adfs_map_release(adfs, old->sector, old_sectors);
    if (result < 0) {
        return give_up(adfs, result);
    }
    return adfs_map_write(adfs) ? 0 : -FILING_DISC_ERROR;
}

result_t adfs_write(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                    const void *data)
{
    struct adfs *adfs = (struct adfs *)volume;
    struct adfs_entry entry;
    result_t result = adfs_path_find(adfs, path, &entry);

    if (result < 0) {
        return result;
    }
    if (entry.is_directory) {
        return -FILING_NOT_FOUND;
    }
    if ((entry.attributes & FILE_LOCKED) != 0) {
        return -FILING_LOCKED;
    }
    if (from > entry.length) {
        return -FILING_OUTSIDE_FILE;
    }
    if (!adfs_is_on_disc(adfs, &entry)) {
        return -FILING_BROKEN_DIRECTORY;
    }
    if (length <= entry.length - from) {
        return bytes_write(adfs->device, entry.sector, from, length, data) ? 0 : -FILING_DISC_ERROR;
    }
    if (length > UINT32_MAX - from) {
        return -FILING_DISC_FULL;
    }
    return write_longer(adfs, &entry, from, length, data);
}
