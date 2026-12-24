/* FAT: writing a part of a file, which can make it longer. The order of the writes is as in
   fat_change.c. */
#include "fat_private.h"

/* Writes bytes to a file's clusters, which must all be there. Those that are together on the disc
   are written at once. */
result_t fat_clusters_write(struct fat *fat, uint32_t cluster, uint32_t from, uint32_t length,
                            const uint8_t *data)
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
        } while (cluster == last + 1 && (bytes <= from || bytes - from < length));
        if (from < bytes) {
            uint32_t count = bytes - from < length ? bytes - from : length;

            if (!bytes_write(fat->device, fat_cluster_sector(fat, first), from, count, data)) {
                return -FILING_DISC_ERROR;
            }
            data += count;
            length -= count;
            from = 0;
        } else {
            from -= bytes;
        }
    }
    return 0;
}

/* Finds the last cluster of a file, and how many it has. */
static result_t count_clusters(struct fat *fat, uint32_t first, uint32_t *last, uint32_t *count)
{
    uint32_t cluster = first;

    *count = 0;
    while (cluster != FAT_END) {
        *last = cluster;
        ++*count;
        result_t result = fat_table_next(fat, *last, &cluster);
        if (result < 0) {
            return result;
        }
        if (*count > fat->cluster_count) {
            return -FILING_BAD_MAP; /* it is a circle */
        }
    }
    return 0;
}

/* Gives a file enough clusters for a new length. */
static result_t extend(struct fat *fat, uint8_t *slot, uint32_t new_length)
{
    uint32_t cluster_bytes = fat->cluster_size * SECTOR_SIZE;
    uint32_t wanted = (new_length / cluster_bytes) + (new_length % cluster_bytes != 0);
    uint32_t first = fat_slot_cluster(slot);
    uint32_t last = 0;
    uint32_t count = 0;
    uint32_t more;

    if (first != 0) {
        result_t result = count_clusters(fat, first, &last, &count);

        if (result < 0) {
            return result;
        }
    }
    if (count >= wanted) {
        return 0;
    }
    result_t result = fat_table_allocate(fat, wanted - count, &more);
    if (result < 0) {
        return result;
    }
    if (first == 0) {
        fat_slot_set_cluster(slot, more);
        return 0;
    }
    return fat_table_append(fat, last, more);
}

/* Writes past the end of a file. */
static result_t write_longer(struct fat *fat, struct fat_directory *directory,
                             struct fat_entry *entry, uint32_t from, uint32_t length,
                             const uint8_t *data)
{
    result_t result = extend(fat, entry->slot, from + length);

    if (result >= 0) {
        result = fat_clusters_write(fat, fat_slot_cluster(entry->slot), from, length, data);
    }
    if (result >= 0 && !fat_table_flush(fat)) {
        result = -FILING_DISC_ERROR;
    }
    if (result >= 0) {
        bytes_put(entry->slot + SLOT_LENGTH, 4, from + length);
        result = fat_slot_write(fat, directory, entry->last_slot, entry->slot);
    }
    if (result < 0) {
        fat_table_forget(fat);
        return result;
    }
    return 0;
}

result_t fat_write(struct volume *volume, const char *path, uint32_t from, uint32_t length,
                   const void *data)
{
    struct fat *fat = (struct fat *)volume;
    struct fat_directory directory;
    struct fat_entry entry;
    result_t result = fat_path_find(fat, path, &directory, &entry);

    if (result < 0) {
        return result;
    }
    if (fat_slot_is_directory(entry.slot)) {
        return -FILING_NOT_FOUND;
    }
    if ((entry.slot[SLOT_ATTRIBUTES] & FAT_READ_ONLY) != 0) {
        return -FILING_LOCKED;
    }
    uint32_t size = bytes_get(entry.slot + SLOT_LENGTH, 4);
    if (from > size) {
        return -FILING_OUTSIDE_FILE;
    }
    if (length <= size - from) {
        return fat_clusters_write(fat, fat_slot_cluster(entry.slot), from, length, data);
    }
    if (length > UINT32_MAX - from) {
        return -FILING_DISC_FULL;
    }
    return write_longer(fat, &directory, &entry, from, length, data);
}
