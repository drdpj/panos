/* ADFS: directories. From AcornDiskWrangler's adfs.cpp.

   A directory has 5 sectors. It begins with a sequence number and "Hugo", and has the same again at
   its end. The number changes when the directory does, so if the two are different, only a part of
   it was written. Between them are up to 47 files, in the order of their names. */
#include "adfs_private.h"

enum {
    MOST_FILES = 47,
    ENTRY_SIZE = 26,
    ENTRIES = 5,
    START_MARK = 1,
    AFTER_ENTRIES = ENTRIES + (MOST_FILES * ENTRY_SIZE),
    OWN_NAME = AFTER_ENTRIES + 1,
    PARENT = AFTER_ENTRIES + 11,
    TITLE = AFTER_ENTRIES + 14,
    TITLE_LENGTH = 19,
    END_SEQUENCE = AFTER_ENTRIES + 47,
    END_MARK = AFTER_ENTRIES + 48,
    MARK_LENGTH = 4,
};

/* Where things are in an entry. */
enum {
    ENTRY_LOAD = 10,
    ENTRY_EXECUTE = 14,
    ENTRY_LENGTH = 18,
    ENTRY_SECTOR = 22,
    ENTRY_SEQUENCE = 25,
};

/* The top bits of the first characters of a name are attributes. */
enum {
    TOP_BIT = 0x80,
    DIRECTORY_AT = 3,
    ATTRIBUTE_COUNT = 5,
};

static const uint8_t mark[MARK_LENGTH] = {'H', 'u', 'g', 'o'};

/* Which attribute each of those bits is. That of a directory is dealt with by itself. */
static const uint32_t attribute_bits[ATTRIBUTE_COUNT] = {
    FILE_READ, FILE_WRITE, FILE_LOCKED, 0, FILE_EXECUTE,
};

/* ---- Names ---- */

/* Returns a negative number if a comes before b, and 0 if they are the same. Capitals don't
   matter. */
static int compare_names(const char *a, const char *b)
{
    while (*a && bytes_capital(*a) == bytes_capital(*b)) {
        a++;
        b++;
    }
    return bytes_capital(*a) - bytes_capital(*b);
}

/* Puts a name in 10 bytes. The rest are filled with 13s. */
static void put_name(uint8_t *to, const char *name)
{
    for (int i = 0; i < ADFS_NAME_LENGTH; i++) {
        to[i] = *name ? (uint8_t)*name : '\r';
        if (*name) {
            name++;
        }
    }
}

static void get_name(const uint8_t *from, char *name)
{
    int length = 0;

    while (length < ADFS_NAME_LENGTH && (from[length] & ~TOP_BIT) >= ' ') {
        name[length] = (char)(from[length] & ~TOP_BIT);
        length++;
    }
    name[length] = 0;
}

/* ---- Files ---- */

static uint32_t entry_at(uint32_t index)
{
    return ENTRIES + (index * ENTRY_SIZE);
}

uint32_t adfs_directory_count(const struct adfs *adfs)
{
    uint32_t count = 0;

    while (count < MOST_FILES && adfs->directory[entry_at(count)] != 0) {
        count++;
    }
    return count;
}

void adfs_directory_get(const struct adfs *adfs, uint32_t index, struct adfs_entry *entry)
{
    const uint8_t *from = &adfs->directory[entry_at(index)];

    get_name(from, entry->name);
    entry->load = bytes_get(from + ENTRY_LOAD, 4);
    entry->execute = bytes_get(from + ENTRY_EXECUTE, 4);
    entry->length = bytes_get(from + ENTRY_LENGTH, 4);
    entry->sector = bytes_get(from + ENTRY_SECTOR, 3);
    entry->sequence = from[ENTRY_SEQUENCE];
    entry->is_directory = (from[DIRECTORY_AT] & TOP_BIT) != 0;
    entry->attributes = 0;
    for (int i = 0; i < ATTRIBUTE_COUNT; i++) {
        if ((from[i] & TOP_BIT) != 0) {
            entry->attributes |= attribute_bits[i];
        }
    }
}

static void put_entry(uint8_t *to, const struct adfs_entry *entry)
{
    put_name(to, entry->name);
    for (int i = 0; i < ATTRIBUTE_COUNT; i++) {
        if ((entry->attributes & attribute_bits[i]) != 0) {
            to[i] |= TOP_BIT;
        }
    }
    if (entry->is_directory) {
        to[DIRECTORY_AT] |= TOP_BIT;
    }
    bytes_put(to + ENTRY_LOAD, 4, entry->load);
    bytes_put(to + ENTRY_EXECUTE, 4, entry->execute);
    bytes_put(to + ENTRY_LENGTH, 4, entry->length);
    bytes_put(to + ENTRY_SECTOR, 3, entry->sector);
    to[ENTRY_SEQUENCE] = entry->sequence;
}

/* Looks for a file. If it is there, sets *index to its place and returns true. */
bool adfs_directory_find(const struct adfs *adfs, const char *name, uint32_t *index)
{
    uint32_t count = adfs_directory_count(adfs);

    for (uint32_t i = 0; i < count; i++) {
        struct adfs_entry entry;

        adfs_directory_get(adfs, i, &entry);
        if (compare_names(entry.name, name) == 0) {
            *index = i;
            return true;
        }
    }
    return false;
}

/* Puts a file in its place among the others. */
result_t adfs_directory_insert(struct adfs *adfs, const struct adfs_entry *new_entry)
{
    uint32_t count = adfs_directory_count(adfs);
    uint32_t index = 0;
    struct adfs_entry entry;

    if (count >= MOST_FILES) {
        return -FILING_DIRECTORY_FULL;
    }
    while (index < count) {
        adfs_directory_get(adfs, index, &entry);
        if (compare_names(entry.name, new_entry->name) > 0) {
            break;
        }
        index++;
    }
    for (uint32_t i = count; i > index; i--) {
        bytes_copy(&adfs->directory[entry_at(i)], &adfs->directory[entry_at(i - 1)], ENTRY_SIZE);
    }
    put_entry(&adfs->directory[entry_at(index)], new_entry);
    return 0;
}

void adfs_directory_remove(struct adfs *adfs, uint32_t index)
{
    uint32_t count = adfs_directory_count(adfs);

    if (index >= count) {
        return;
    }
    uint32_t last = count - 1;
    for (uint32_t i = index; i < last; i++) {
        bytes_copy(&adfs->directory[entry_at(i)], &adfs->directory[entry_at(i + 1)], ENTRY_SIZE);
    }
    bytes_clear(&adfs->directory[entry_at(last)], ENTRY_SIZE);
}

/* ---- The directory itself ---- */

static bool has_mark(const uint8_t *at)
{
    for (int i = 0; i < MARK_LENGTH; i++) {
        if (at[i] != mark[i]) {
            return false;
        }
    }
    return true;
}

result_t adfs_directory_read(struct adfs *adfs, uint32_t sector)
{
    const uint8_t *directory = adfs->directory;

    adfs->directory_sector = 0;
    if (sector < ADFS_ROOT || sector + ADFS_DIRECTORY_SECTORS > adfs->device->sector_count) {
        return -FILING_BROKEN_DIRECTORY;
    }
    if (!adfs->device->read(adfs->device, sector, ADFS_DIRECTORY_SECTORS, adfs->directory)) {
        return -FILING_DISC_ERROR;
    }
    if (!has_mark(directory + START_MARK) || !has_mark(directory + END_MARK) ||
        directory[0] != directory[END_SEQUENCE]) {
        return -FILING_BROKEN_DIRECTORY;
    }
    adfs->directory_sector = sector;
    return 0;
}

bool adfs_directory_write(struct adfs *adfs)
{
    return adfs->device->write(adfs->device, adfs->directory_sector, ADFS_DIRECTORY_SECTORS,
                               adfs->directory);
}

uint8_t adfs_directory_sequence(const struct adfs *adfs)
{
    return adfs->directory[0];
}

/* Adds 1 to the sequence number, which has two decimal digits. After 99 it is 0. */
void adfs_directory_changed(struct adfs *adfs)
{
    uint32_t sequence = adfs->directory[0];

    sequence++;
    if ((sequence & 0xF) > 9) {
        sequence += 6;
    }
    if (sequence > 0x99) {
        sequence = 0;
    }
    adfs->directory[0] = (uint8_t)sequence;
    adfs->directory[END_SEQUENCE] = (uint8_t)sequence;
}

/* A directory has its own name in it, and where its parent is. */
void adfs_directory_set_name(struct adfs *adfs, const char *name, uint32_t parent)
{
    put_name(&adfs->directory[OWN_NAME], name);
    bytes_put(&adfs->directory[PARENT], 3, parent);
}

/* Makes an empty directory in memory. Its title is the same as its name. */
void adfs_directory_clear(struct adfs *adfs, uint32_t sector, const char *name, uint32_t parent)
{
    uint8_t *title = &adfs->directory[TITLE];

    bytes_clear(adfs->directory, ADFS_DIRECTORY_SIZE);
    bytes_copy(&adfs->directory[START_MARK], mark, MARK_LENGTH);
    bytes_copy(&adfs->directory[END_MARK], mark, MARK_LENGTH);
    adfs_directory_set_name(adfs, name, parent);
    while (*name) {
        *title = (uint8_t)*name;
        title++;
        name++;
    }
    *title = '\r';
    adfs->directory_sector = sector;
}
