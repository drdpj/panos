/* Sectors of 256 bytes, on a disc with blocks of 512. blocks.h describes this. */
#include "blocks.h"

static bool in_range(const struct block_device *device, uint32_t sector, uint32_t count)
{
    return sector <= device->sector_count && count <= device->sector_count - sector;
}

static bool read_sectors(struct block_device *device, uint32_t sector, uint32_t count, void *to)
{
    struct blocks *blocks = (struct blocks *)device;
    uint8_t *bytes = to;
    uint8_t pair[BLOCK_SIZE];

    if (!in_range(device, sector, count)) {
        return false;
    }
    while (count != 0) {
        if (sector % SECTORS_IN_BLOCK == 0 && count >= SECTORS_IN_BLOCK) {
            uint32_t whole = count / SECTORS_IN_BLOCK;

            if (!blocks->read(blocks, sector / SECTORS_IN_BLOCK, whole, bytes)) {
                return false;
            }
            bytes += whole * BLOCK_SIZE;
            sector += whole * SECTORS_IN_BLOCK;
            count -= whole * SECTORS_IN_BLOCK;
        } else {
            if (!blocks->read(blocks, sector / SECTORS_IN_BLOCK, 1, pair)) {
                return false;
            }
            bytes_copy(bytes, pair + (sector % SECTORS_IN_BLOCK * SECTOR_SIZE), SECTOR_SIZE);
            bytes += SECTOR_SIZE;
            sector++;
            count--;
        }
    }
    return true;
}

static bool write_sectors(struct block_device *device, uint32_t sector, uint32_t count,
                          const void *from)
{
    struct blocks *blocks = (struct blocks *)device;
    const uint8_t *bytes = from;
    uint8_t pair[BLOCK_SIZE];

    if (!in_range(device, sector, count)) {
        return false;
    }
    while (count != 0) {
        uint32_t block = sector / SECTORS_IN_BLOCK;

        if (sector % SECTORS_IN_BLOCK == 0 && count >= SECTORS_IN_BLOCK) {
            uint32_t whole = count / SECTORS_IN_BLOCK;

            if (!blocks->write(blocks, block, whole, bytes)) {
                return false;
            }
            bytes += whole * BLOCK_SIZE;
            sector += whole * SECTORS_IN_BLOCK;
            count -= whole * SECTORS_IN_BLOCK;
        } else {
            if (!blocks->read(blocks, block, 1, pair)) {
                return false;
            }
            bytes_copy(pair + (sector % SECTORS_IN_BLOCK * SECTOR_SIZE), bytes, SECTOR_SIZE);
            if (!blocks->write(blocks, block, 1, pair)) {
                return false;
            }
            bytes += SECTOR_SIZE;
            sector++;
            count--;
        }
    }
    return true;
}

void blocks_start(struct blocks *blocks, uint32_t count)
{
    blocks->device.sector_count =
        count < UINT32_MAX / SECTORS_IN_BLOCK ? count * SECTORS_IN_BLOCK : UINT32_MAX;
    blocks->device.read = read_sectors;
    blocks->device.write = write_sectors;
}
