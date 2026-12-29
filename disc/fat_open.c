/* FAT: finding a disc's layout, from its first sector. */
#include "fat_private.h"

enum {
    BOOT_SIZE = 512,
    SIGNATURE = 510, /* 55 AA */
    PARTITIONS = 446,
    PARTITION_SIZE = 16,
    PARTITION_COUNT = 4,
    PC_SECTORS = 512 / SECTOR_SIZE, /* partitions count in PC sectors */
};

/* Where things are in the boot sector. */
enum {
    BOOT_SECTOR_BYTES = 11,
    BOOT_CLUSTER_SECTORS = 13,
    BOOT_RESERVED = 14,
    BOOT_TABLE_COUNT = 16,
    BOOT_ROOT_SLOTS = 17,
    BOOT_SECTORS = 19,
    BOOT_TABLE_SIZE = 22,
    BOOT_SECTORS_32 = 32,
    BOOT_TABLE_SIZE_32 = 36,
    BOOT_FLAGS_32 = 40,
    BOOT_VERSION_32 = 42,
    BOOT_ROOT_32 = 44,
    BOOT_INFORMATION_32 = 48,
};

/* The number of clusters decides the size of the numbers in the table. */
enum {
    MOST_FAT12_CLUSTERS = 4084,
    MOST_FAT16_CLUSTERS = 65524,
};

static bool is_power_of_2(uint32_t number)
{
    return number != 0 && (number & (number - 1)) == 0;
}

/* A number that has 2 bytes, or if they are 0, 4 bytes somewhere else. */
static uint32_t either(const uint8_t *boot, int small, int large)
{
    uint32_t number = bytes_get(boot + small, 2);

    return number != 0 ? number : bytes_get(boot + large, 4);
}

static int choose_bits(uint32_t cluster_count)
{
    if (cluster_count <= MOST_FAT12_CLUSTERS) {
        return 12;
    }
    return cluster_count <= MOST_FAT16_CLUSTERS ? 16 : 32;
}

const char *fat_kind(const struct fat *fat)
{
    if (fat->bits == 12) {
        return "FAT12";
    }
    return fat->bits == 16 ? "FAT16" : "FAT32";
}

/* Reads what FAT32 has more than the others. */
static bool read_information(struct fat *fat, const uint8_t *boot, uint32_t start, uint32_t scale)
{
    uint8_t bytes[BOOT_SIZE];
    uint32_t sector = bytes_get(boot + BOOT_INFORMATION_32, 2);
    uint32_t flags = bytes_get(boot + BOOT_FLAGS_32, 2);

    fat->root_cluster = bytes_get(boot + BOOT_ROOT_32, 4);
    if ((flags & 0x80) != 0) {
        fat->table += (flags & 15) * fat->table_size; /* only this copy of the table is in use */
        fat->table_count = 1;
    }
    if (bytes_get(boot + BOOT_VERSION_32, 2) != 0 || sector == 0 || sector == 0xFFFF) {
        return bytes_get(boot + BOOT_VERSION_32, 2) == 0;
    }
    sector = start + (sector * scale);
    if (!bytes_read(fat->device, sector, 0, sizeof bytes, bytes)) {
        return false;
    }
    if (bytes_get(bytes, 4) != 0x41615252 || bytes_get(bytes + 484, 4) != 0x61417272) {
        return true; /* there is nothing here to keep right */
    }
    fat->information = sector;
    fat->free_clusters = bytes_get(bytes + 488, 4);
    fat->next_free = bytes_get(bytes + 492, 4);
    if (fat->free_clusters > fat->cluster_count) {
        fat->free_clusters = FAT_UNKNOWN;
    }
    return true;
}

/* Works out the layout from a boot sector. Returns false if this isn't a FAT disc. */
static bool read_layout(struct fat *fat, const uint8_t *boot, uint32_t start)
{
    uint32_t sector_bytes = bytes_get(boot + BOOT_SECTOR_BYTES, 2);
    uint32_t scale = sector_bytes / SECTOR_SIZE; /* from the disc's sectors to ours */
    uint32_t sectors = either(boot, BOOT_SECTORS, BOOT_SECTORS_32);

    if (!is_power_of_2(sector_bytes) || scale == 0 || scale > 16 ||
        !is_power_of_2(boot[BOOT_CLUSTER_SECTORS]) || boot[BOOT_TABLE_COUNT] == 0 ||
        bytes_get(boot + BOOT_RESERVED, 2) == 0 ||
        sectors > (fat->device->sector_count - start) / scale) {
        return false;
    }
    fat->cluster_size = boot[BOOT_CLUSTER_SECTORS] * scale;
    fat->table = start + (bytes_get(boot + BOOT_RESERVED, 2) * scale);
    fat->table_size = either(boot, BOOT_TABLE_SIZE, BOOT_TABLE_SIZE_32) * scale;
    fat->table_count = boot[BOOT_TABLE_COUNT];
    fat->root = fat->table + (fat->table_size * fat->table_count);
    fat->root_size = bytes_get(boot + BOOT_ROOT_SLOTS, 2) * SLOT_SIZE;
    fat->root_cluster = 0;
    fat->data = fat->root + ((fat->root_size + sector_bytes - 1) / sector_bytes * scale);

    uint32_t end = start + (sectors * scale);
    if (fat->table_size == 0 || fat->data >= end) {
        return false;
    }
    fat->cluster_count = (end - fat->data) / fat->cluster_size;
    fat->bits = choose_bits(fat->cluster_count);
    fat->information = 0;
    fat->free_clusters = FAT_UNKNOWN;
    fat->next_free = FIRST_CLUSTER;
    if ((fat->bits == 32) != (fat->root_size == 0)) {
        return false;
    }
    return fat->bits != 32 || read_information(fat, boot, start, scale);
}

/* Is there a FAT disc that begins at this sector? */
static bool open_at(struct fat *fat, uint32_t start)
{
    uint8_t boot[BOOT_SIZE];

    if (start >= fat->device->sector_count ||
        !bytes_read(fat->device, start, 0, sizeof boot, boot)) {
        return false;
    }
    return boot[SIGNATURE] == 0x55 && boot[SIGNATURE + 1] == 0xAA && read_layout(fat, boot, start);
}

result_t fat_open(struct fat *fat, struct block_device *device)
{
    uint8_t first[BOOT_SIZE];

    fat->volume.system = &fat_system;
    for (uint32_t i = 0; i < FAT_MOST_KEPT; i++) {
        fat->kept_clusters[i] = 0;
    }
    fat->device = device;
    fat->table_changed = false;
    fat->table_sector = FAT_UNKNOWN;
    fat->slot_sector = FAT_UNKNOWN;
    if (open_at(fat, 0)) {
        return 0;
    }
    if (!bytes_read(device, 0, 0, sizeof first, first)) {
        return -FILING_DISC_ERROR;
    }
    for (int i = 0; i < PARTITION_COUNT && first[SIGNATURE] == 0x55; i++) {
        const uint8_t *partition = &first[PARTITIONS + (i * PARTITION_SIZE)];
        uint32_t start = bytes_get(partition + 8, 4);

        if (start != 0 && start < device->sector_count && open_at(fat, start * PC_SECTORS)) {
            return 0;
        }
    }
    return -FILING_BAD_MAP;
}
