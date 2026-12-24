/* ADFS: opening a disc, and reading from it. The rules for the disc come from AcornDiskWrangler, by
   Daniel Jameson, which holds its changes in memory. This writes each to the disc at once. */
#include "adfs_private.h"

/* ---- Finding out about files ---- */

static void describe(const struct adfs_entry *entry, struct file *file)
{
    int i = 0;

    for (; entry->name[i]; i++) {
        file->name[i] = entry->name[i];
        file->short_name[i] = entry->name[i];
    }
    file->name[i] = 0;
    file->short_name[i] = 0;
    file->load = entry->load;
    file->execute = entry->execute;
    file->length = entry->length;
    file->attributes = entry->attributes;
    file->is_directory = entry->is_directory;
}

static result_t find(struct volume *volume, const char *path, struct file *file)
{
    struct adfs_entry entry;
    result_t result = adfs_path_find((struct adfs *)volume, path, &entry);

    if (result >= 0) {
        describe(&entry, file);
    }
    return result;
}

static result_t list(struct volume *volume, const char *path, uint32_t index, struct file *file)
{
    struct adfs *adfs = (struct adfs *)volume;
    struct adfs_entry entry;
    result_t result = adfs_path_find(adfs, path, &entry);

    if (result < 0) {
        return result;
    }
    if (!entry.is_directory) {
        return -FILING_NOT_FOUND;
    }
    result = adfs_directory_read(adfs, entry.sector);
    if (result < 0) {
        return result;
    }
    if (index >= adfs_directory_count(adfs)) {
        return 0;
    }
    adfs_directory_get(adfs, index, &entry);
    describe(&entry, file);
    return 1;
}

/* ---- Reading ---- */

/* Are all the sectors of a file on the disc? */
bool adfs_is_on_disc(const struct adfs *adfs, const struct adfs_entry *entry)
{
    uint32_t count = adfs->device->sector_count;

    return entry->sector < count && adfs_sectors(entry->length) <= count - entry->sector;
}

static result_t read(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                     void *to)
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
    if (from > entry.length || length > entry.length - from) {
        return -FILING_OUTSIDE_FILE;
    }
    if (!adfs_is_on_disc(adfs, &entry)) {
        return -FILING_BROKEN_DIRECTORY;
    }
    return bytes_read(adfs->device, entry.sector, from, length, to) ? 0 : -FILING_DISC_ERROR;
}

/* ---- Opening ---- */

result_t adfs_open(struct adfs *adfs, struct block_device *device)
{
    static const struct filing_system system = {
        .find = find,
        .list = list,
        .read = read,
        .save = adfs_save,
        .write = adfs_write,
        .set = adfs_set,
        .remove = adfs_remove,
        .rename = adfs_rename,
        .make_directory = adfs_make_directory,
    };

    adfs->volume.system = &system;
    adfs->device = device;
    result_t result = adfs_map_read(adfs);
    if (result < 0) {
        return result;
    }
    return adfs_directory_read(adfs, ADFS_ROOT);
}
