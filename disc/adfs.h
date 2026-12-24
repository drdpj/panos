/* ADFS discs with the old kind of map, as on the BBC Micro's floppy and hard discs. */
#ifndef ADFS_H
#define ADFS_H

#include "filing.h"

enum {
    ADFS_MAP_SIZE = 2 * SECTOR_SIZE,
    ADFS_DIRECTORY_SECTORS = 5,
    ADFS_DIRECTORY_SIZE = ADFS_DIRECTORY_SECTORS * SECTOR_SIZE,
};

struct adfs {
    struct volume volume; /* first, so that a pointer to one is a pointer to the other */
    struct block_device *device;
    uint8_t map[ADFS_MAP_SIZE];
    uint8_t directory[ADFS_DIRECTORY_SIZE]; /* the last that was read */
    uint32_t directory_sector;              /* where it is, or 0 if there is none here */
};

/* Reads and checks the map and the root directory. Fails if this isn't an ADFS disc. */
result_t adfs_open(struct adfs *adfs, struct block_device *device);

#endif
