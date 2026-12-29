/* FAT: directories as rows of slots, with 32 bytes each. A file has one slot, and before it one for
   each 13 characters of its long name. */
#include "fat_private.h"

enum {
    LARGEST_DIRECTORY = 65536, /* slots */
};

void fat_directory_start(struct fat_directory *directory, uint32_t first)
{
    directory->first = first;
    directory->cluster = first;
    directory->number = 0;
}

static uint32_t slots_in_cluster(const struct fat *fat)
{
    return fat->cluster_size * (SECTOR_SIZE / SLOT_SIZE);
}

/* Goes to the cluster that has a slot. Returns 0 if the directory ends before it, and otherwise
   1. */
static result_t go_to(struct fat *fat, struct fat_directory *directory, uint32_t index)
{
    uint32_t wanted = index / slots_in_cluster(fat);

    if (index >= LARGEST_DIRECTORY) {
        return 0;
    }
    if (wanted < directory->number) {
        fat_directory_start(directory, directory->first);
    }
    while (directory->number < wanted) {
        uint32_t next;
        result_t result = fat_table_next(fat, directory->cluster, &next);

        if (result < 0 || next == FAT_END) {
            return result;
        }
        directory->cluster = next;
        directory->number++;
    }
    return 1;
}

/* Finds the sector that a slot is in. Returns 1, or 0 if the directory ends before it. */
static result_t find_slot(struct fat *fat, struct fat_directory *directory, uint32_t index,
                          uint32_t *sector)
{
    if (directory->first == 0) {
        *sector = fat->root + (index * SLOT_SIZE / SECTOR_SIZE);
        return index < fat->root_size / SLOT_SIZE;
    }
    result_t result = go_to(fat, directory, index);
    if (result > 0) {
        *sector = fat_cluster_sector(fat, directory->cluster) +
                  (index % slots_in_cluster(fat) * SLOT_SIZE / SECTOR_SIZE);
    }
    return result;
}

/* Returns 1, or 0 if the directory ends before this slot. The slots of a directory are read one
   after another, so the sector is kept for the next. */
result_t fat_slot_read(struct fat *fat, struct fat_directory *directory, uint32_t index,
                       uint8_t *slot)
{
    uint32_t sector;
    result_t result = find_slot(fat, directory, index, &sector);

    if (result <= 0) {
        return result;
    }
    if (sector != fat->slot_sector) {
        fat->slot_sector = FAT_UNKNOWN;
        if (!fat->device->read(fat->device, sector, 1, fat->slot_bytes)) {
            return -FILING_DISC_ERROR;
        }
        fat->slot_sector = sector;
    }
    bytes_copy(slot, fat->slot_bytes + (index * SLOT_SIZE % SECTOR_SIZE), SLOT_SIZE);
    return 1;
}

/* The same. */
result_t fat_slot_write(struct fat *fat, struct fat_directory *directory, uint32_t index,
                        const uint8_t *slot)
{
    uint32_t sector;
    result_t result = find_slot(fat, directory, index, &sector);

    if (result <= 0) {
        return result;
    }
    fat->slot_sector = FAT_UNKNOWN;
    if (!bytes_write(fat->device, sector, index * SLOT_SIZE % SECTOR_SIZE, SLOT_SIZE, slot)) {
        return -FILING_DISC_ERROR;
    }
    return 1;
}

/* Fills a cluster with zeros. */
result_t fat_cluster_clear(struct fat *fat, uint32_t cluster)
{
    static const uint8_t zeros[SECTOR_SIZE];

    fat->slot_sector = FAT_UNKNOWN; /* it may be one of these, from an earlier directory */
    for (uint32_t i = 0; i < fat->cluster_size; i++) {
        if (!fat->device->write(fat->device, fat_cluster_sector(fat, cluster) + i, 1, zeros)) {
            return -FILING_DISC_ERROR;
        }
    }
    return 0;
}

/* Adds an empty cluster to the end of a directory. A root that isn't in clusters can't grow. */
result_t fat_directory_extend(struct fat *fat, struct fat_directory *directory)
{
    uint32_t new_cluster;
    uint32_t next = directory->cluster;
    uint32_t last = next;

    if (directory->first == 0) {
        return -FILING_DIRECTORY_FULL;
    }
    while (next != FAT_END) {
        last = next;
        result_t result = fat_table_next(fat, last, &next);
        if (result < 0) {
            return result;
        }
    }
    result_t result = fat_table_allocate(fat, 1, &new_cluster);
    if (result >= 0) {
        result = fat_cluster_clear(fat, new_cluster);
    }
    if (result >= 0) {
        result = fat_table_append(fat, last, new_cluster);
    }
    if (result >= 0 && !fat_table_flush(fat)) {
        result = -FILING_DISC_ERROR;
    }
    return result;
}

/* ---- What is in a slot ---- */

uint32_t fat_slot_cluster(const uint8_t *slot)
{
    return bytes_get(slot + SLOT_CLUSTER_HIGH, 2) << 16 | bytes_get(slot + SLOT_CLUSTER, 2);
}

void fat_slot_set_cluster(uint8_t *slot, uint32_t cluster)
{
    bytes_put(slot + SLOT_CLUSTER, 2, cluster);
    bytes_put(slot + SLOT_CLUSTER_HIGH, 2, cluster >> 16);
}

bool fat_slot_is_directory(const uint8_t *slot)
{
    return (slot[SLOT_ATTRIBUTES] & FAT_DIRECTORY) != 0;
}

/* Whether a file can't be changed or moved: it says so itself, or it is in use as a disc. */
bool fat_slot_is_locked(const struct fat *fat, const uint8_t *slot)
{
    const uint32_t cluster = fat_slot_cluster(slot);
    bool is_kept = false;

    for (uint32_t i = 0; i < FAT_MOST_KEPT; i++) {
        is_kept |= cluster != 0 && fat->kept_clusters[i] == cluster;
    }
    return is_kept || (slot[SLOT_ATTRIBUTES] & FAT_READ_ONLY) != 0;
}
