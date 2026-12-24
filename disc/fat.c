/* FAT: reading files, and finding out about them. The rules for FAT12 and FAT16 were checked
   against those in DiskWranglerCore, by Daniel Jameson. */
#include "fat_private.h"

/* ---- Finding out about files ---- */

/* Copies a name, with '/' in place of each dot. */
static void copy_name(const char *from, char *to)
{
    for (; *from; from++) {
        *to = *from == '.' ? '/' : *from;
        to++;
    }
    *to = 0;
}

static void describe(const struct fat_entry *entry, struct file *file)
{
    fat_short_to_name(entry->slot, file->short_name);
    copy_name(file->short_name, file->short_name);
    copy_name(entry->name, file->name);
    file->is_directory = fat_slot_is_directory(entry->slot);
    file->length = file->is_directory ? 0 : bytes_get(entry->slot + SLOT_LENGTH, 4);
    file->attributes = FILE_READ | FILE_WRITE;
    if ((entry->slot[SLOT_ATTRIBUTES] & FAT_READ_ONLY) != 0) {
        file->attributes = FILE_READ | FILE_LOCKED;
    }
    fat_date_get(entry->slot, file);
}

static bool is_root(const char *path)
{
    return path[0] == '$' && path[1] == 0;
}

static result_t find(struct volume *volume, const char *path, struct file *file)
{
    struct fat_directory directory;
    struct fat_entry entry;

    if (is_root(path)) {
        const struct file root = {
            .name = "$",
            .attributes = FILE_READ | FILE_WRITE,
            .is_directory = true,
        };

        *file = root;
        return 0;
    }
    result_t result = fat_path_find((struct fat *)volume, path, &directory, &entry);
    if (result >= 0) {
        describe(&entry, file);
    }
    return result;
}

/* A directory has itself and its parent in it, under these names. */
static bool is_dots(const struct fat_entry *entry)
{
    return entry->slot[0] == '.';
}

static result_t list(struct volume *volume, const char *path, uint32_t index, struct file *file)
{
    struct fat *fat = (struct fat *)volume;
    struct fat_directory directory;
    struct fat_entry entry;
    uint32_t from = 0;

    fat_directory_start(&directory, fat->root_cluster);
    if (!is_root(path)) {
        result_t result = fat_path_find(fat, path, &directory, &entry);

        if (result < 0) {
            return result;
        }
        if (!fat_slot_is_directory(entry.slot)) {
            return -FILING_NOT_FOUND;
        }
        fat_directory_start(&directory, fat_slot_cluster(entry.slot));
    }
    for (;;) {
        result_t result = fat_entry_next(fat, &directory, from, &entry);

        if (result <= 0) {
            return result;
        }
        if (!is_dots(&entry)) {
            if (index == 0) {
                describe(&entry, file);
                return 1;
            }
            index--;
        }
        from = entry.last_slot + 1;
    }
}

/* ---- Reading ---- */

/* Reads bytes of a file from its clusters. Those that are together on the disc are read at once. */
static result_t read_clusters(struct fat *fat, uint32_t cluster, uint32_t from, uint32_t length,
                              uint8_t *to)
{
    uint32_t cluster_bytes = fat->cluster_size * SECTOR_SIZE;

    while (length != 0) {
        uint32_t first = cluster;
        uint32_t last;
        uint32_t bytes = 0;

        do {
            last = cluster;
            bytes += cluster_bytes;
            result_t result = fat_table_next(fat, last, &cluster);
            if (result < 0) {
                return result;
            }
        } while (cluster == last + 1 && bytes < from + length);
        if (from < bytes) {
            uint32_t count = bytes - from < length ? bytes - from : length;

            if (!bytes_read(fat->device, fat_cluster_sector(fat, first), from, count, to)) {
                return -FILING_DISC_ERROR;
            }
            to += count;
            length -= count;
            from = 0;
        } else {
            from -= bytes;
        }
        if (length != 0 && cluster == FAT_END) {
            return -FILING_BAD_MAP; /* there are fewer clusters than the length needs */
        }
    }
    return 0;
}

static result_t read(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                     void *to)
{
    struct fat *fat = (struct fat *)volume;
    struct fat_directory directory;
    struct fat_entry entry;
    result_t result =
        is_root(path) ? -FILING_NOT_FOUND : fat_path_find(fat, path, &directory, &entry);

    if (result < 0) {
        return result;
    }
    if (fat_slot_is_directory(entry.slot)) {
        return -FILING_NOT_FOUND;
    }
    uint32_t size = bytes_get(entry.slot + SLOT_LENGTH, 4);
    if (from > size || length > size - from) {
        return -FILING_OUTSIDE_FILE;
    }
    return read_clusters(fat, fat_slot_cluster(entry.slot), from, length, to);
}

const struct filing_system fat_system = {
    .find = find,
    .list = list,
    .read = read,
    .save = fat_save,
    .write = fat_write,
    .set = fat_set,
    .remove = fat_remove,
    .rename = fat_rename,
    .make_directory = fat_make_directory,
};
