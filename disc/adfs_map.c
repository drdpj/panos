/* ADFS: the map of free space, in the first two sectors. From AcornDiskWrangler's adfs.cpp.

   The first sector has where each free piece of the disc begins, and the second has how long each
   is. They are numbers of 3 bytes, in the order of the pieces on the disc. No two pieces touch. */
#include "adfs_private.h"

enum {
    MOST_PIECES = 82,
    LENGTHS = SECTOR_SIZE, /* where the second sector is */
    DISC_SIZE = 0xFC,
    CHECK_1 = 0xFF,
    LIST_END = LENGTHS + 0xFE, /* 3 for each piece */
    CHECK_2 = LENGTHS + 0xFF,
};

/* ---- Pieces ---- */

static uint32_t piece_count(const struct adfs *adfs)
{
    return adfs->map[LIST_END] / 3u;
}

static uint32_t piece_start(const struct adfs *adfs, uint32_t index)
{
    return bytes_get(&adfs->map[index * 3], 3);
}

static uint32_t piece_length(const struct adfs *adfs, uint32_t index)
{
    return bytes_get(&adfs->map[LENGTHS + (index * 3)], 3);
}

static uint32_t piece_end(const struct adfs *adfs, uint32_t index)
{
    return piece_start(adfs, index) + piece_length(adfs, index);
}

static void set_piece(struct adfs *adfs, uint32_t index, uint32_t start, uint32_t length)
{
    bytes_put(&adfs->map[index * 3], 3, start);
    bytes_put(&adfs->map[LENGTHS + (index * 3)], 3, length);
}

static void remove_piece(struct adfs *adfs, uint32_t index)
{
    uint32_t last = piece_count(adfs) - 1;

    for (uint32_t i = index; i < last; i++) {
        set_piece(adfs, i, piece_start(adfs, i + 1), piece_length(adfs, i + 1));
    }
    set_piece(adfs, last, 0, 0);
    adfs->map[LIST_END] = (uint8_t)(last * 3);
}

/* There must be room for it. */
static void insert_piece(struct adfs *adfs, uint32_t index, uint32_t start, uint32_t length)
{
    uint32_t count = piece_count(adfs);

    for (uint32_t i = count; i > index; i--) {
        set_piece(adfs, i, piece_start(adfs, i - 1), piece_length(adfs, i - 1));
    }
    set_piece(adfs, index, start, length);
    adfs->map[LIST_END] = (uint8_t)((count + 1) * 3);
}

/* ---- Reading and writing ---- */

/* The check byte of a sector, as Acorn's ADFS works it out: all the others are added, from the last
   to the first, and each carry goes into the next addition. */
static uint8_t check_byte(const uint8_t *sector)
{
    uint32_t sum = 0xFF;

    for (int i = SECTOR_SIZE - 2; i >= 0; i--) {
        sum = (sum & 0xFF) + (sum >> 8) + sector[i];
    }
    return (uint8_t)sum;
}

/* Are the pieces in order, apart from each other, and inside the disc? */
static bool pieces_are_good(const struct adfs *adfs)
{
    uint32_t disc_size = bytes_get(&adfs->map[DISC_SIZE], 3);
    uint32_t after = ADFS_FIRST_DATA;

    if (adfs->map[LIST_END] % 3 != 0 || piece_count(adfs) > MOST_PIECES) {
        return false;
    }
    for (uint32_t i = 0; i < piece_count(adfs); i++) {
        if (piece_start(adfs, i) < after || piece_length(adfs, i) == 0 ||
            piece_end(adfs, i) > disc_size) {
            return false;
        }
        after = piece_end(adfs, i);
    }
    return disc_size > ADFS_FIRST_DATA && disc_size <= adfs->device->sector_count;
}

result_t adfs_map_read(struct adfs *adfs)
{
    if (!adfs->device->read(adfs->device, 0, 2, adfs->map)) {
        return -FILING_DISC_ERROR;
    }
    if (adfs->map[CHECK_1] != check_byte(adfs->map) ||
        adfs->map[CHECK_2] != check_byte(adfs->map + LENGTHS) || !pieces_are_good(adfs)) {
        return -FILING_BAD_MAP;
    }
    return 0;
}

bool adfs_map_write(struct adfs *adfs)
{
    adfs->map[CHECK_1] = check_byte(adfs->map);
    adfs->map[CHECK_2] = check_byte(adfs->map + LENGTHS);
    return adfs->device->write(adfs->device, 0, 2, adfs->map);
}

/* ---- Allocating ---- */

/* Where an empty file says it is, though it has no sectors. */
uint32_t adfs_map_first_free(const struct adfs *adfs)
{
    return piece_count(adfs) != 0 ? piece_start(adfs, 0) : ADFS_FIRST_DATA;
}

/* Takes sectors from the start of a piece, and returns the first. */
static uint32_t take(struct adfs *adfs, uint32_t index, uint32_t sectors)
{
    uint32_t start = piece_start(adfs, index);

    set_piece(adfs, index, start + sectors, piece_length(adfs, index) - sectors);
    if (piece_length(adfs, index) == 0) {
        remove_piece(adfs, index);
    }
    return start;
}

/* Takes sectors from the smallest piece that has enough. A file has to be all in one place, so this
   fails if no piece is long enough, even if there are enough in all. */
bool adfs_map_allocate(struct adfs *adfs, uint32_t sectors, uint32_t *start)
{
    uint32_t best = MOST_PIECES;

    for (uint32_t i = 0; i < piece_count(adfs); i++) {
        if (piece_length(adfs, i) >= sectors &&
            (best == MOST_PIECES || piece_length(adfs, i) < piece_length(adfs, best))) {
            best = i;
        }
    }
    if (best == MOST_PIECES) {
        return false;
    }
    *start = take(adfs, best, sectors);
    return true;
}

/* Takes sectors from the longest piece, for a file that may need more after them. */
bool adfs_map_allocate_longest(struct adfs *adfs, uint32_t sectors, uint32_t *start)
{
    uint32_t longest = 0;

    for (uint32_t i = 1; i < piece_count(adfs); i++) {
        if (piece_length(adfs, i) > piece_length(adfs, longest)) {
            longest = i;
        }
    }
    if (piece_count(adfs) == 0 || piece_length(adfs, longest) < sectors) {
        return false;
    }
    *start = take(adfs, longest, sectors);
    return true;
}

/* Takes the sectors from "start" on, if they are free. */
bool adfs_map_extend(struct adfs *adfs, uint32_t start, uint32_t sectors)
{
    for (uint32_t i = 0; i < piece_count(adfs); i++) {
        if (piece_start(adfs, i) == start && piece_length(adfs, i) >= sectors) {
            (void)take(adfs, i, sectors);
            return true;
        }
    }
    return false;
}

/* Gives sectors back, and joins them to the free pieces that they touch. */
result_t adfs_map_release(struct adfs *adfs, uint32_t start, uint32_t sectors)
{
    uint32_t count = piece_count(adfs);
    uint32_t end = start + sectors;
    uint32_t next = 0;

    if (sectors == 0) {
        return 0;
    }
    while (next < count && piece_start(adfs, next) < start) {
        next++;
    }
    if (start < ADFS_FIRST_DATA || end > bytes_get(&adfs->map[DISC_SIZE], 3) ||
        (next > 0 && piece_end(adfs, next - 1) > start) ||
        (next < count && piece_start(adfs, next) < end)) {
        return -FILING_BAD_MAP; /* some of them are free already */
    }

    bool touches_next = next < count && piece_start(adfs, next) == end;
    if (next > 0 && piece_end(adfs, next - 1) == start) {
        uint32_t new_end = touches_next ? piece_end(adfs, next) : end;

        set_piece(adfs, next - 1, piece_start(adfs, next - 1),
                  new_end - piece_start(adfs, next - 1));
        if (touches_next) {
            remove_piece(adfs, next);
        }
    } else if (touches_next) {
        set_piece(adfs, next, start, piece_end(adfs, next) - start);
    } else if (count < MOST_PIECES) {
        insert_piece(adfs, next, start, sectors);
    } else {
        return -FILING_MAP_FULL;
    }
    return 0;
}

/* How many sectors hold this many bytes? */
uint32_t adfs_sectors(uint32_t bytes)
{
    return (bytes / SECTOR_SIZE) + (bytes % SECTOR_SIZE != 0);
}
