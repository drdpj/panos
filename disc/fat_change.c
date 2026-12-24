/* FAT: saving, deleting and changing files.

   As with ADFS, the order of the writes is such that if the machine stops halfway, the most that
   can happen is that some clusters are lost. */
#include "fat_private.h"

/* Forgets what is in memory, as it may be wrong. Returns the error. */
static result_t give_up(struct fat *fat, result_t error)
{
    fat_table_forget(fat);
    return error;
}

static result_t flush(struct fat *fat)
{
    return fat_table_flush(fat) ? 0 : give_up(fat, -FILING_DISC_ERROR);
}

/* Frees the clusters of a file that isn't in any directory now. An empty file has none. */
static result_t release(struct fat *fat, uint32_t cluster)
{
    if (cluster == 0) {
        return 0;
    }
    result_t result = fat_table_release(fat, cluster);
    return result < 0 ? give_up(fat, result) : flush(fat);
}

static uint8_t attributes_of(const struct file *file)
{
    return (file->attributes & FILE_LOCKED) != 0 ? FAT_ARCHIVE | FAT_READ_ONLY : FAT_ARCHIVE;
}

/* ---- Saving ---- */

/* Allocates clusters and writes a file's data in them. Nothing points to them yet. */
static result_t write_data(struct fat *fat, const uint8_t *data, uint32_t length, uint32_t *first)
{
    uint32_t cluster_bytes = fat->cluster_size * SECTOR_SIZE;
    uint32_t count = (length / cluster_bytes) + (length % cluster_bytes != 0);
    result_t result = fat_table_allocate(fat, count, first);

    if (result < 0) {
        return result;
    }
    result = fat_clusters_write(fat, *first, 0, length, data);
    if (result < 0) {
        (void)release(fat, *first);
        return result;
    }
    return flush(fat);
}

/* Puts a file in the place of an old one. Its name doesn't change. */
static result_t replace(struct fat *fat, struct fat_directory *directory, struct fat_entry *old,
                        const struct file *file, const uint8_t *data)
{
    uint32_t old_cluster = fat_slot_cluster(old->slot);
    uint32_t cluster;

    if (fat_slot_is_directory(old->slot)) {
        return -FILING_ALREADY_EXISTS;
    }
    if ((old->slot[SLOT_ATTRIBUTES] & FAT_READ_ONLY) != 0) {
        return -FILING_LOCKED;
    }
    result_t result = write_data(fat, data, file->length, &cluster);
    if (result < 0) {
        return result;
    }
    old->slot[SLOT_ATTRIBUTES] = attributes_of(file);
    fat_slot_set_cluster(old->slot, cluster);
    bytes_put(old->slot + SLOT_LENGTH, 4, file->length);
    fat_date_put(old->slot, file);
    result = fat_slot_write(fat, directory, old->last_slot, old->slot);
    return result < 0 ? give_up(fat, result) : release(fat, old_cluster);
}

/* Puts a new file or directory, whose clusters are ready, in its directory. */
static result_t add(struct fat *fat, struct fat_directory *directory, const char *name,
                    uint8_t attributes, uint32_t cluster, const struct file *file)
{
    uint8_t slot[SLOT_SIZE];

    bytes_clear(slot, sizeof slot);
    slot[SLOT_ATTRIBUTES] = attributes;
    fat_slot_set_cluster(slot, cluster);
    bytes_put(slot + SLOT_LENGTH, 4, file->length);
    fat_date_put(slot, file);
    bytes_copy(slot + SLOT_CREATED_TIME, slot + SLOT_TIME, 4);
    result_t result = fat_entry_insert(fat, directory, name, slot);
    if (result < 0) {
        (void)release(fat, cluster);
        return result;
    }
    return 0;
}

result_t fat_save(struct volume *volume, const char *path, const struct file *file,
                  const void *data)
{
    struct fat *fat = (struct fat *)volume;
    struct fat_directory directory;
    struct fat_entry old;
    char name[LONGEST_FILE_NAME + 1];
    uint32_t cluster;

    result_t result = fat_path_parent(fat, path, &directory, name);
    if (result >= 0) {
        result = fat_entry_find(fat, &directory, name, &old);
    }
    if (result < 0) {
        return result;
    }
    if (result > 0) {
        return replace(fat, &directory, &old, file, data);
    }
    result = write_data(fat, data, file->length, &cluster);
    if (result < 0) {
        return result;
    }
    return add(fat, &directory, name, attributes_of(file), cluster, file);
}

/* ---- Other changes ---- */

result_t fat_set(struct volume *volume, const char *path, const struct file *file)
{
    struct fat *fat = (struct fat *)volume;
    struct fat_directory directory;
    struct fat_entry entry;
    result_t result = fat_path_find(fat, path, &directory, &entry);

    if (result < 0) {
        return result;
    }
    uint32_t attributes = entry.slot[SLOT_ATTRIBUTES] & ~(uint32_t)FAT_READ_ONLY;
    if ((file->attributes & FILE_LOCKED) != 0) {
        attributes |= FAT_READ_ONLY;
    }
    entry.slot[SLOT_ATTRIBUTES] = (uint8_t)attributes;
    fat_date_put(entry.slot, file);
    result = fat_slot_write(fat, &directory, entry.last_slot, entry.slot);
    return result < 0 ? result : 0;
}

/* Is there nothing in a directory but itself and its parent? Returns 1 or 0. */
static result_t is_empty(struct fat *fat, uint32_t cluster)
{
    struct fat_directory directory;
    struct fat_entry entry;

    fat_directory_start(&directory, cluster);
    result_t result = fat_entry_next(fat, &directory, 0, &entry);
    while (result > 0 && entry.slot[0] == '.') {
        result = fat_entry_next(fat, &directory, entry.last_slot + 1, &entry);
    }
    return result < 0 ? result : result == 0;
}

result_t fat_remove(struct volume *volume, const char *path)
{
    struct fat *fat = (struct fat *)volume;
    struct fat_directory directory;
    struct fat_entry entry;
    result_t result = fat_path_find(fat, path, &directory, &entry);

    if (result < 0) {
        return result;
    }
    if ((entry.slot[SLOT_ATTRIBUTES] & FAT_READ_ONLY) != 0) {
        return -FILING_LOCKED;
    }
    if (fat_slot_is_directory(entry.slot)) {
        result = is_empty(fat, fat_slot_cluster(entry.slot));
        if (result <= 0) {
            return result < 0 ? result : -FILING_DIRECTORY_NOT_EMPTY;
        }
    }
    result = fat_entry_remove(fat, &directory, &entry);
    return result < 0 ? result : release(fat, fat_slot_cluster(entry.slot));
}

/* Makes the first cluster of a directory, with itself and its parent in it. */
static result_t write_new_directory(struct fat *fat, uint32_t parent, uint32_t *cluster)
{
    const struct file no_date = {.load = 0};
    struct fat_directory directory;
    uint8_t slot[SLOT_SIZE];

    result_t result = fat_table_allocate(fat, 1, cluster);
    if (result >= 0) {
        result = fat_cluster_clear(fat, *cluster);
    }
    if (result < 0) {
        return result;
    }
    fat_directory_start(&directory, *cluster);
    bytes_clear(slot, sizeof slot);
    for (int i = 0; i < SHORT_NAME_SIZE; i++) {
        slot[i] = i == 0 ? '.' : ' ';
    }
    slot[SLOT_ATTRIBUTES] = FAT_DIRECTORY;
    fat_date_put(slot, &no_date);
    fat_slot_set_cluster(slot, *cluster);
    result = fat_slot_write(fat, &directory, 0, slot);
    if (result < 0) {
        return result;
    }
    slot[1] = '.';
    fat_slot_set_cluster(slot, parent == fat->root_cluster ? 0 : parent);
    result = fat_slot_write(fat, &directory, 1, slot);
    return result < 0 ? result : flush(fat);
}

result_t fat_make_directory(struct volume *volume, const char *path)
{
    const struct file no_date = {.load = 0};
    struct fat *fat = (struct fat *)volume;
    struct fat_directory directory;
    struct fat_entry entry;
    char name[LONGEST_FILE_NAME + 1];
    uint32_t cluster;

    result_t result = fat_path_parent(fat, path, &directory, name);
    if (result >= 0) {
        result = fat_entry_find(fat, &directory, name, &entry);
    }
    if (result != 0) {
        return result < 0 ? result : -FILING_ALREADY_EXISTS;
    }
    result = write_new_directory(fat, directory.first, &cluster);
    if (result < 0) {
        return result;
    }
    return add(fat, &directory, name, FAT_DIRECTORY, cluster, &no_date);
}
