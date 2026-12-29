/* A disc that is a file on a FAT disc. file_disc.h describes this. */
#include "file_disc.h"
#include "fat_private.h"

/* Finds where some sector is, and how many follow it there. Returns 0 if there are none. */
static uint32_t find(const struct file_disc *disc, uint32_t sector, uint32_t *place)
{
    for (uint32_t i = 0; i < disc->piece_count; i++) {
        if (sector < disc->pieces[i].count) {
            *place = disc->pieces[i].sector + sector;
            return disc->pieces[i].count - sector;
        }
        sector -= disc->pieces[i].count;
    }
    return 0;
}

/* Reads to "to", or writes from "from". The other is null. */
static bool transfer(const struct file_disc *disc, uint32_t sector, uint32_t count, uint8_t *to,
                     const uint8_t *from)
{
    uint32_t done = 0;

    while (done < count) {
        uint32_t place = 0;
        uint32_t some = find(disc, sector + done, &place);
        bool is_good;

        if (some == 0) {
            return false;
        }
        some = some < count - done ? some : count - done;
        if (to) {
            is_good = disc->under->read(disc->under, place, some, to + (done * SECTOR_SIZE));
        } else {
            is_good = disc->under->write(disc->under, place, some, from + (done * SECTOR_SIZE));
        }
        if (!is_good) {
            return false;
        }
        done += some;
    }
    return true;
}

static bool read_sectors(struct block_device *device, uint32_t sector, uint32_t count, void *to)
{
    return transfer((const struct file_disc *)device, sector, count, to, 0);
}

static bool write_sectors(struct block_device *device, uint32_t sector, uint32_t count,
                          const void *from)
{
    return transfer((const struct file_disc *)device, sector, count, 0, from);
}

/* Adds a cluster to the pieces. Returns false if there isn't room. */
static bool add_cluster(struct file_disc *disc, const struct fat *fat, uint32_t cluster)
{
    const uint32_t sector = fat_cluster_sector(fat, cluster);
    const uint32_t count = disc->piece_count;

    if (count != 0 && disc->pieces[count - 1].sector + disc->pieces[count - 1].count == sector) {
        disc->pieces[count - 1].count += fat->cluster_size;
        return true;
    }
    if (count == FILE_DISC_PIECES) {
        return false;
    }
    disc->pieces[count].sector = sector;
    disc->pieces[count].count = fat->cluster_size;
    disc->piece_count++;
    return true;
}

result_t file_disc_open(struct file_disc *disc, struct fat *fat, const char *path)
{
    struct fat_directory directory;
    struct fat_entry entry;
    result_t result = fat_path_find(fat, path, &directory, &entry);

    if (result < 0) {
        return result;
    }
    disc->device.sector_count = bytes_get(entry.slot + SLOT_LENGTH, 4) / SECTOR_SIZE;
    disc->device.read = read_sectors;
    disc->device.write = write_sectors;
    disc->under = fat->device;
    disc->piece_count = 0;
    if (fat_slot_is_directory(entry.slot) || disc->device.sector_count == 0) {
        return -FILING_NOT_FOUND;
    }

    const uint32_t first = fat_slot_cluster(entry.slot);
    uint32_t cluster = first;
    for (uint32_t done = 0; done < disc->device.sector_count; done += fat->cluster_size) {
        if (!add_cluster(disc, fat, cluster)) {
            return -FILING_MAP_FULL;
        }
        result = fat_table_next(fat, cluster, &cluster);
        if (result < 0) {
            return result;
        }
    }
    for (uint32_t i = 0; i < FAT_MOST_KEPT; i++) {
        if (fat->kept_clusters[i] == 0 || fat->kept_clusters[i] == first) {
            fat->kept_clusters[i] = first;
            return 0;
        }
    }
    return -FILING_MAP_FULL;
}
