/* FAT: the table that the discs are named after.

   The disc is divided into clusters. The table has a number for each. It is 0 if the cluster is
   free. If it is a part of a file, it is the next cluster of the file, or a high number for the
   last. The numbers have 12, 16 or 32 bits. The highest 4 of the 32 mean something else, and must
   be kept.

   One sector of the table is in memory. It is written when another is wanted, and by
   fat_table_flush. */
#include "fat_private.h"

enum {
    INFORMATION_FREE = 488, /* where the free clusters are in FAT32's information */
    INFORMATION_NEXT = 492,
};

static const uint32_t FAT32_BITS = 0x0FFFFFFFu;

/* ---- The sector in memory ---- */

static bool write_sector(struct fat *fat)
{
    for (uint32_t copy = 0; fat->table_changed && copy < fat->table_count; copy++) {
        uint32_t sector = fat->table + (copy * fat->table_size) + fat->table_sector;

        if (!fat->device->write(fat->device, sector, 1, fat->table_bytes)) {
            return false;
        }
    }
    fat->table_changed = false;
    return true;
}

/* Returns the place in memory of a byte of the table, or null if the disc fails. */
static uint8_t *table_byte(struct fat *fat, uint32_t offset)
{
    uint32_t sector = offset / SECTOR_SIZE;

    if (sector != fat->table_sector) {
        if (!write_sector(fat)) {
            return 0;
        }
        fat->table_sector = FAT_UNKNOWN;
        if (!fat->device->read(fat->device, fat->table + sector, 1, fat->table_bytes)) {
            return 0;
        }
        fat->table_sector = sector;
    }
    return &fat->table_bytes[offset % SECTOR_SIZE];
}

/* Writes what has changed. */
bool fat_table_flush(struct fat *fat)
{
    uint8_t numbers[8];

    if (!write_sector(fat)) {
        return false;
    }
    if (fat->information == 0) {
        return true;
    }
    bytes_put(numbers, 4, fat->free_clusters);
    bytes_put(numbers + 4, 4, fat->next_free);
    return bytes_write(fat->device, fat->information, INFORMATION_FREE, sizeof numbers, numbers);
}

/* Forgets what is in memory, after something has failed. */
void fat_table_forget(struct fat *fat)
{
    fat->table_changed = false;
    fat->table_sector = FAT_UNKNOWN;
    fat->free_clusters = FAT_UNKNOWN;
}

/* ---- Numbers ---- */

/* Where a cluster's number begins, in bytes. */
static uint32_t offset_of(const struct fat *fat, uint32_t cluster)
{
    return fat->bits == 12 ? cluster + (cluster / 2) : cluster * ((uint32_t)fat->bits / 8);
}

static int size_of(const struct fat *fat)
{
    return fat->bits == 32 ? 4 : 2;
}

/* Gets the bytes that a number is in. For FAT12 they have half of another number too. */
static bool get_raw(struct fat *fat, uint32_t cluster, uint32_t *raw)
{
    uint8_t bytes[4];

    for (int i = 0; i < size_of(fat); i++) {
        const uint8_t *byte = table_byte(fat, offset_of(fat, cluster) + (uint32_t)i);

        if (!byte) {
            return false;
        }
        bytes[i] = *byte;
    }
    *raw = bytes_get(bytes, size_of(fat));
    return true;
}

static bool get_number(struct fat *fat, uint32_t cluster, uint32_t *number)
{
    uint32_t raw;

    if (!get_raw(fat, cluster, &raw)) {
        return false;
    }
    if (fat->bits == 12) {
        raw = cluster % 2 != 0 ? raw >> 4 : raw & 0xFFF;
    }
    *number = raw & FAT32_BITS;
    return true;
}

static bool set_number(struct fat *fat, uint32_t cluster, uint32_t value)
{
    uint32_t raw;

    if (!get_raw(fat, cluster, &raw)) {
        return false;
    }
    if (fat->bits == 32) {
        raw = (raw & ~FAT32_BITS) | (value & FAT32_BITS);
    } else if (fat->bits == 16) {
        raw = value;
    } else if (cluster % 2 != 0) {
        raw = (raw & 0xF) | value << 4;
    } else {
        raw = (raw & 0xF000) | (value & 0xFFF);
    }
    for (int i = 0; i < size_of(fat); i++) {
        uint8_t *byte = table_byte(fat, offset_of(fat, cluster) + (uint32_t)i);

        if (!byte) {
            return false;
        }
        *byte = (uint8_t)(raw >> (8 * i));
        fat->table_changed = true;
    }
    return true;
}

/* ---- Files ---- */

static bool is_cluster(const struct fat *fat, uint32_t cluster)
{
    return cluster >= FIRST_CLUSTER && cluster - FIRST_CLUSTER < fat->cluster_count;
}

uint32_t fat_cluster_sector(const struct fat *fat, uint32_t cluster)
{
    return fat->data + ((cluster - FIRST_CLUSTER) * fat->cluster_size);
}

/* Does a number mean that a file ends here? The highest 8 of each size do. */
static bool is_end(const struct fat *fat, uint32_t number)
{
    if (fat->bits == 32) {
        return number >= FAT32_BITS - 7;
    }
    return number >= (1u << fat->bits) - 8;
}

/* Finds the next cluster of a file. After the last it is FAT_END. */
result_t fat_table_next(struct fat *fat, uint32_t cluster, uint32_t *next)
{
    if (!is_cluster(fat, cluster)) {
        return -FILING_BAD_MAP;
    }
    if (!get_number(fat, cluster, next)) {
        return -FILING_DISC_ERROR;
    }
    if (is_end(fat, *next)) {
        *next = FAT_END;
        return 0;
    }
    return is_cluster(fat, *next) ? 0 : -FILING_BAD_MAP;
}

/* Looks for a free cluster, from "*cluster" on and then from the start of the disc. */
static result_t find_free(struct fat *fat, uint32_t *cluster)
{
    for (uint32_t i = 0; i < fat->cluster_count; i++) {
        uint32_t number;

        if (!is_cluster(fat, *cluster)) {
            *cluster = FIRST_CLUSTER;
        }
        if (!get_number(fat, *cluster, &number)) {
            return -FILING_DISC_ERROR;
        }
        if (number == 0) {
            return 0;
        }
        ++*cluster;
    }
    return -FILING_DISC_FULL;
}

static void count_free(struct fat *fat, uint32_t change)
{
    if (fat->free_clusters != FAT_UNKNOWN) {
        fat->free_clusters += change;
    }
}

/* Joins new clusters to the last cluster of a file. */
result_t fat_table_append(struct fat *fat, uint32_t last, uint32_t new_first)
{
    return set_number(fat, last, new_first) ? 0 : -FILING_DISC_ERROR;
}

/* Gives back the clusters that were allocated before there were no more. Some of the table may have
   been written with them in it, so it has to be written again. */
static result_t undo(struct fat *fat, uint32_t first, result_t error)
{
    if (first != 0 && (fat_table_release(fat, first) < 0 || !fat_table_flush(fat))) {
        return -FILING_DISC_ERROR;
    }
    return error;
}

/* Allocates a file's clusters. If there aren't enough, none are allocated. */
result_t fat_table_allocate(struct fat *fat, uint32_t count, uint32_t *first)
{
    uint32_t last = FAT_END;

    *first = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t cluster = fat->next_free;
        result_t result = find_free(fat, &cluster);

        if (result < 0) {
            return undo(fat, *first, result);
        }
        if (!set_number(fat, cluster, FAT_END) ||
            (last != FAT_END && fat_table_append(fat, last, cluster) < 0)) {
            return -FILING_DISC_ERROR;
        }
        if (*first == 0) {
            *first = cluster;
        }
        last = cluster;
        fat->next_free = cluster + 1;
        count_free(fat, 0u - 1);
    }
    return 0;
}

/* Frees all the clusters of a file. */
result_t fat_table_release(struct fat *fat, uint32_t first)
{
    uint32_t cluster = first;

    while (cluster != FAT_END) {
        uint32_t next;
        result_t result = fat_table_next(fat, cluster, &next);

        if (result < 0) {
            return result;
        }
        if (!set_number(fat, cluster, 0)) {
            return -FILING_DISC_ERROR;
        }
        if (cluster < fat->next_free) {
            fat->next_free = cluster;
        }
        count_free(fat, 1);
        cluster = next;
    }
    return 0;
}
