/* FAT discs: FAT12, FAT16 and FAT32, with long names. They are what PCs, memory cards and QEMU's
   shared folders use.

   Differences from Acorn's discs:
     A dot in a name is shown as '/', and '/' in a path means a dot. "README.TXT" is "README/TXT".
     There are no load and execution addresses, but Panos keeps a file's date in them. So a file's
     date on the disc is given as a pair of addresses. Any others are lost when a file is saved.
     A character that isn't in Latin-1 is shown as '_'. */
#ifndef FAT_H
#define FAT_H

#include "filing.h"

enum {
    FAT_MOST_KEPT = 2,
};

struct fat {
    struct volume volume; /* first, so that a pointer to one is a pointer to the other */
    struct block_device *device;

    /* The layout. Sectors here have 256 bytes, whatever the disc's own have. */
    int bits;              /* 12, 16 or 32: the size of a number in the table */
    uint32_t table;        /* the first sector of the table */
    uint32_t table_size;   /* sectors in one copy of the table */
    uint32_t table_count;  /* how many copies there are */
    uint32_t root;         /* the first sector of a FAT12 or FAT16 disc's root */
    uint32_t root_size;    /* how many bytes it has */
    uint32_t root_cluster; /* where a FAT32 disc's root begins. 0 for the others */
    uint32_t data;         /* the sector of cluster 2, which is the first */
    uint32_t cluster_size; /* in sectors */
    uint32_t cluster_count;

    /* FAT32 keeps the number of free clusters, in a sector of its own. */
    uint32_t information;   /* its sector, or 0 if there is none */
    uint32_t free_clusters; /* or FAT_UNKNOWN */
    uint32_t next_free;     /* where to begin to look for one */

    /* The first clusters of files that must stay where they are, or 0. file_disc.h says why. */
    uint32_t kept_clusters[FAT_MOST_KEPT];

    /* The sector of the table that was used last. */
    uint8_t table_bytes[SECTOR_SIZE];
    uint32_t table_sector; /* from the start of the table, or FAT_UNKNOWN */
    bool table_changed;

    /* The sector of a directory that was read last. */
    uint8_t slot_bytes[SECTOR_SIZE];
    uint32_t slot_sector; /* or FAT_UNKNOWN */
};

/* "FAT12", "FAT16" or "FAT32". */
const char *fat_kind(const struct fat *fat);

/* Finds a FAT disc, or the first FAT partition of a disc that has partitions. */
result_t fat_open(struct fat *fat, struct block_device *device);

#endif
